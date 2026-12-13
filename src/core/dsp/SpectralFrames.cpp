#include "core/dsp/SpectralFrames.h"

#include <signalsmith-linear/fft.h>

#include <cmath>
#include <numbers>

namespace cyfrin
{
namespace
{
constexpr float turn = 2.0f * std::numbers::pi_v<float>;
}

struct SpectralFrames::Transform
{
    explicit Transform(std::size_t size) : fft(size), time(size) {}
    signalsmith::linear::SplitFFT<float, true> fft;
    std::vector<Complex> time;
};

SpectralFrames::SpectralFrames() = default;
SpectralFrames::~SpectralFrames() = default;

void SpectralFrames::prepareFrames(double sampleRate)
{
    size = analysisSize(sampleRate);
    hop = size / 8;
    sourceStart = size / 2 - hop;
    inputMask = size - 1;
    const auto fftSize = 2 * size;
    transformMask = fftSize - 1;
    inputBands = 1 + std::min(size, static_cast<std::size_t>(16000.0 * static_cast<double>(fftSize) / sampleRate));
    transform = std::make_unique<Transform>(fftSize);
    transformWork = transform->fft.steps();

    history.resize(size);
    output.resize(size);
    window.resize(size);
    synthesisWindow.resize(2 * hop);
    spectrum.resize(fftSize);
    bands.resize(size + 1);
    const auto hann = [](std::size_t i, std::size_t length)
    {
        return 0.5f - 0.5f * std::cos(turn * static_cast<float>(i) / static_cast<float>(length));
    };
    for (std::size_t i = 0; i < size; ++i)
        window[i] = std::pow(hann(i, size), 0.65f);
    // Synthesize the center of the analysis frame. Half-overlapped synthesis ramps sum to unity.
    for (std::size_t i = 0; i < synthesisWindow.size(); ++i)
        synthesisWindow[i] = hann(i, synthesisWindow.size()) / (window[sourceStart + i] * static_cast<float>(fftSize));
    resetFrames();
}

void SpectralFrames::resetFrames() noexcept
{
    std::ranges::fill(history, Stereo {});
    std::ranges::fill(output, Stereo {});
    position = elapsed = 0;
    pending = false;
}

SpectralFrames::Output SpectralFrames::processFrame(Stereo input, bool analyse) noexcept
{
    const Output result { history[(position + size / 4) & inputMask], output[position] };
    history[position] = input;
    output[position] = {};
    position = (position + 1) & inputMask;
    ++elapsed;
    if (pending)
        advanceFrame();
    if (elapsed == hop)
        beginFrame(analyse);
    return result;
}

void SpectralFrames::beginFrame(bool analyse) noexcept
{
    if (analyse)
    {
        auto& time = transform->time;
        std::ranges::fill(time, Complex {});
        for (std::size_t i = 0; i < size; ++i)
        {
            const auto [left, right] = history[(position + i) & inputMask];
            const auto bin = (i + spectrum.size() - size / 2) & transformMask;
            // Pack both real channels into one complex transform.
            time[bin] = Complex(left, right) * window[i];
        }
    }
    frameStarted();
    outputStart = (position + hop) & inputMask;
    elapsed = work = 0;
    pending = true;
    analyseFrame = analyse;
}

void SpectralFrames::advanceFrame() noexcept
{
    const auto mapping = analyseFrame ? transformWork : 0;
    const auto total = mapping + transformWork + 2;
    const auto ready = total * elapsed / hop;
    while (pending && work < ready)
    {
        const auto task = work++;
        if (task == mapping)
            pending = renderBands();
        else if (task == total - 1)
            overlap();
        else if (task < mapping)
            transform->fft.fft(task, transform->time.data(), spectrum.data());
        else
            transform->fft.ifft(task - mapping - 1, spectrum.data(), transform->time.data());
    }
}

bool SpectralFrames::renderBands() noexcept
{
    constexpr Complex negativeHalfI { 0.0f, -0.5f }, imaginary { 0.0f, 1.0f };
    if (analyseFrame)
    {
        for (std::size_t bin = 1; bin < inputBands; ++bin)
        {
            const auto forward = spectrum[bin], reverse = std::conj(spectrum[spectrum.size() - bin]);
            bands[bin] = { (forward + reverse) * 0.5f, (forward - reverse) * negativeHalfI };
        }
    }
    if (!renderSpectrum(bands))
        return false;
    spectrum[0] = spectrum[size] = {};
    for (std::size_t bin = 1; bin < size; ++bin)
    {
        const auto [left, right] = bands[bin];
        spectrum[bin] = left + imaginary * right;
        spectrum[spectrum.size() - bin] = std::conj(left) + imaginary * std::conj(right);
    }
    return true;
}

void SpectralFrames::overlap() noexcept
{
    for (std::size_t i = 0; i < synthesisWindow.size(); ++i)
    {
        const auto bin = (i + sourceStart + spectrum.size() - size / 2) & transformMask;
        const auto sample = transform->time[bin] * synthesisWindow[i];
        auto& frame = output[(outputStart + i) & inputMask];
        frame[0] += sample.real();
        frame[1] += sample.imag();
    }
    pending = false;
}

float SpectralFrames::radiansPerBin() const noexcept
{
    return turn * static_cast<float>(hop) / static_cast<float>(spectrum.size());
}

float SpectralFrames::phaseAdvance(const Band& current, const Band& previous, float expected) noexcept
{
    const auto correlation = current.left * std::conj(previous.left) + current.right * std::conj(previous.right);
    return correlation == Complex {} ? expected : expected + std::remainder(std::arg(correlation) - expected, turn);
}

void SpectralFrames::findPeaks(std::span<const Band> source, std::span<float> energy, std::vector<int>& peaks) noexcept
{
    float maximumEnergy = 0.0f;
    for (std::size_t bin = 1; bin < energy.size(); ++bin)
    {
        energy[bin] = std::norm(source[bin].left) + std::norm(source[bin].right);
        maximumEnergy = std::max(maximumEnergy, energy[bin]);
    }
    peaks.clear();
    const auto threshold = std::max(1.0e-14f, maximumEnergy * 1.0e-8f);
    for (std::size_t bin = 1; bin + 1 < energy.size(); ++bin)
        if (energy[bin] > threshold && energy[bin] > energy[bin - 1] && energy[bin] >= energy[bin + 1])
            peaks.push_back(static_cast<int>(bin));
}
} // namespace cyfrin
