#include "apps/standalone/AudioLoopbackMeasurement.h"

#include "apps/standalone/AudioPeakHold.h"

#include <signalsmith-linear/fft.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <complex>
#include <numbers>
#include <utility>

namespace cyfrin
{
namespace
{
constexpr double maxLoopbackSeconds = 0.5;

struct Energy
{
    double sum = 0, squares = 0;

    void include(double sample) noexcept
    {
        sum += sample;
        squares += sample * sample;
    }

    void advance(double leaving, double entering) noexcept
    {
        sum += entering - leaving;
        squares += entering * entering - leaving * leaving;
    }

    double centred(double size) const noexcept { return std::max(0.0, squares - sum * sum / size); }
};

template <class Sample>
Sample* firstChannel(Sample* const* channels, int count) noexcept
{
    for (int index = 0; channels != nullptr && index < count; ++index)
        if (channels[index] != nullptr)
            return channels[index];
    return nullptr;
}
} // namespace

std::optional<AudioLoopbackMeasurement::Capture> AudioLoopbackMeasurement::prepare(double sampleRate)
{
    if (!std::isfinite(sampleRate) || sampleRate < 8000.0 || sampleRate > 384000.0)
        return std::nullopt;

    const auto framesFor = [sampleRate](double seconds) { return static_cast<std::size_t>(std::lround(seconds * sampleRate)); };
    const auto leadFrames = framesFor(0.08);
    const auto probeFrames = framesFor(0.04);
    Capture test { sampleRate, leadFrames, std::vector<float>(probeFrames),
                   std::vector<float>(leadFrames + probeFrames + framesFor(maxLoopbackSeconds)) };
    constexpr auto turn = 2.0 * std::numbers::pi_v<double>;
    const auto topFrequency = std::min(4800.0, sampleRate * 0.4);
    for (std::size_t i = 0; i < probeFrames; ++i)
    {
        const auto progress = static_cast<double>(i) / static_cast<double>(probeFrames - 1);
        const auto time = static_cast<double>(i) / sampleRate;
        const auto window = 0.5 - 0.5 * std::cos(turn * progress);
        const auto phase = turn * time * (350.0 + 0.5 * (topFrequency - 350.0) * progress);
        test.probe[i] = static_cast<float>(0.05 * window * std::sin(phase));
    }
    return test;
}

void AudioLoopbackMeasurement::start(Capture next) noexcept
{
    capture = std::move(next);
    position = 0;
    status = State::measuring;
}

void AudioLoopbackMeasurement::interrupt() noexcept
{
    if (active())
        status = State::interrupted;
    else if (status == State::finished)
        status = State::idle;
}

std::optional<AudioLoopbackMeasurement::Capture> AudioLoopbackMeasurement::takeCapture() noexcept
{
    if (status != State::captured)
        return std::nullopt;
    status = State::finished;
    return std::exchange(capture, std::nullopt);
}

bool AudioLoopbackMeasurement::process(const float* const* inputs, int inputCount, float* const* outputs,
                                       int outputCount, int frames) noexcept
{
    if (status != State::measuring || frames <= 0)
        return false;
    const auto* input = firstChannel(inputs, inputCount);
    auto* output = firstChannel(outputs, outputCount);
    if (input == nullptr || output == nullptr)
    {
        interrupt();
        return false;
    }

    auto& test = *capture;
    const auto count = std::min(test.input.size() - position, static_cast<std::size_t>(frames));
    std::copy_n(input, count, test.input.data() + position);
    for (int channel = 0; channel < outputCount; ++channel)
        if (outputs[channel] != nullptr)
            std::fill_n(outputs[channel], frames, 0.0f);

    const auto start = std::max(position, test.leadFrames);
    const auto end = std::min(position + count, test.leadFrames + test.probe.size());
    if (start < end)
        std::copy_n(test.probe.data() + (start - test.leadFrames), end - start, output + (start - position));

    position += count;
    if (position == test.input.size())
        status = State::captured;
    return true;
}

AudioLoopbackMeasurement::Result AudioLoopbackMeasurement::analyse(const Capture& test)
{
    if (test.probe.empty() || test.leadFrames > test.input.size()
        || test.probe.size() > test.input.size() - test.leadFrames)
        return { Outcome::invalid };
    if (std::ranges::any_of(test.input, [](float sample) { return !std::isfinite(sample); }))
        return { Outcome::invalid };
    if (std::ranges::any_of(test.input, [](float sample) { return std::abs(sample) >= AudioPeakHold::clipLevel; }))
        return { Outcome::clipped };

    const auto length = static_cast<double>(test.probe.size());
    const auto fftSize = std::bit_ceil(test.input.size() + test.probe.size() - 1);
    using Complex = std::complex<double>;
    signalsmith::linear::FFT<double> fft(fftSize);
    std::vector<Complex> probe(fftSize), returned(fftSize), response(fftSize), spectrum(fftSize);
    Energy reference;
    for (std::size_t i = 0; i < test.probe.size(); ++i)
    {
        probe[i] = test.probe[i];
        reference.include(test.probe[i]);
    }
    std::copy(test.input.begin(), test.input.end(), returned.begin());
    fft.fft(probe.data(), spectrum.data());
    fft.fft(returned.data(), response.data());
    for (std::size_t i = 0; i < fftSize; ++i)
        spectrum[i] = std::conj(spectrum[i]) * response[i];
    fft.ifft(spectrum.data(), returned.data());

    const auto lastOffset = test.input.size() - test.probe.size();
    std::vector<double> matches(lastOffset - test.leadFrames + 1);
    Energy window;
    for (std::size_t i = 0; i < test.probe.size(); ++i)
        window.include(test.input[test.leadFrames + i]);
    const auto probeEnergy = reference.centred(length);
    constexpr auto minRms = 0.0001;
    constexpr auto minCorrelation = 0.55;
    for (std::size_t offset = test.leadFrames; offset <= lastOffset; ++offset)
    {
        const auto inputEnergy = window.centred(length);
        const auto dot = std::abs(returned[offset].real() / static_cast<double>(fftSize) - reference.sum * window.sum / length);
        if (inputEnergy >= length * minRms * minRms && dot >= minCorrelation * std::sqrt(inputEnergy * probeEnergy))
            matches[offset - test.leadFrames] = dot;
        if (offset < lastOffset)
            window.advance(test.input[offset], test.input[offset + test.probe.size()]);
    }

    const auto best = std::ranges::max_element(matches);
    if (*best == 0.0)
        return { Outcome::noReturn };
    const auto delay = static_cast<int>(best - matches.begin());
    const auto echoSpacing = static_cast<int>(std::lround(test.sampleRate * 0.002));
    for (std::size_t i = 0; i < matches.size(); ++i)
        if (std::abs(static_cast<int>(i) - delay) >= echoSpacing && matches[i] >= 0.8 * *best)
            return { Outcome::ambiguous };

    return { Outcome::measured, delay, test.sampleRate };
}
} // namespace cyfrin
