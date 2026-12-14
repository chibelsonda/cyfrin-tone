#include "features/analyzer/ToneDelayAnalysis.h"

#include "core/dsp/DspPrimitives.h"
#include "core/serialization/Wave.h"
#include "features/analyzer/ToneReference.h"

#include <signalsmith-linear/fft.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <complex>
#include <numeric>
#include <span>
#include <stdexcept>

namespace cyfrin
{
namespace
{
constexpr auto analysisRate = 6000u;
constexpr auto alignmentMs = 25;
constexpr auto shortestDelayMs = 50;
constexpr auto longestDelayMs = 2000;

constexpr int framesForMs(int milliseconds) { return static_cast<int>(analysisRate) * milliseconds / 1000; }

std::vector<float> analysisChannel(std::span<const float> samples, unsigned rate, const ToneReferenceProfile& passage)
{
    if (samples.empty())
        return {};
    if (rate < 22050 || rate > 192000 || passage.sampleRate != rate || passage.firstFrame > samples.size()
        || passage.frameCount > samples.size() - passage.firstFrame
        || passage.frameCount > ToneReferenceProfile::maxDurationSeconds * static_cast<std::size_t>(rate))
        throw std::runtime_error("Invalid delay analysis passage");

    const auto excerpt = samples.subspan(passage.firstFrame, passage.frameCount);
    const auto ratio = static_cast<double>(rate) / analysisRate;
    const auto frames = static_cast<std::size_t>(static_cast<double>(excerpt.size()) / ratio);
    std::vector<float> output(frames);
    const auto coefficient = lowpassCoefficient(2300.0f, rate);
    OnePole first, second;
    std::size_t start = 0;
    for (std::size_t i = 0; i < frames; ++i)
    {
        const auto end = static_cast<std::size_t>(static_cast<double>(i + 1) * ratio);
        float sum = 0;
        for (auto j = start; j < end; ++j)
            sum += second.process(first.process(excerpt[j], coefficient), coefficient);
        output[i] = sum / static_cast<float>(end - start);
        start = end;
    }
    return output;
}

double energy(std::span<const float> samples)
{
    return std::inner_product(samples.begin(), samples.end(), samples.begin(), 0.0);
}

using Complex = std::complex<float>;

void loadSignal(std::span<const float> input, std::span<Complex> destination)
{
    std::ranges::fill(destination, Complex {});
    constexpr auto taper = static_cast<std::size_t>(framesForMs(10));
    for (std::size_t i = 0; i < input.size(); ++i)
    {
        const auto edge = std::min({ i, input.size() - 1 - i, taper });
        destination[i] = input[i] * static_cast<float>(edge) / static_cast<float>(taper);
    }
}

struct Peak
{
    int lag = 0;
    double magnitude = 0;
};

class DelayResponse
{
public:
    DelayResponse(std::span<const float> dry, std::size_t referenceFrames)
        : size(std::bit_ceil(dry.size() + referenceFrames - 1)), transform(size),
          source(size), work(size), response(size)
    {
        loadSignal(dry, work);
        transform.fft(work.data(), source.data());
        const auto pitchBand = std::span(source).subspan(binForHz(90.0), binForHz(2600.0) - binForHz(90.0));
        auto strongest = 0.0f;
        for (const auto sample : pitchBand)
            strongest = std::max(strongest, std::norm(sample));
        floor = strongest * 0.0003f;
        const auto activeBins = std::ranges::count_if(pitchBand, [this](const auto& sample)
        {
            return std::norm(sample) > floor;
        });
        hasSpectrum = floor > 0.0f && static_cast<std::size_t>(activeBins) > pitchBand.size() / 40;
    }

    std::optional<double> findRepeat(std::span<const float> reference, std::size_t dryFrames)
    {
        if (!hasSpectrum || reference.empty() || energy(reference) <= 1.0e-8)
            return std::nullopt;

        loadSignal(reference, work);
        transform.fft(work.data(), response.data());
        for (std::size_t bin = 0; bin < size; ++bin)
        {
            const auto frequency = static_cast<double>(std::min(bin, size - bin)) * analysisRate / static_cast<double>(size);
            const auto band = std::clamp((frequency - 90.0) / 110.0, 0.0, 1.0)
                * std::clamp((2600.0 - frequency) / 400.0, 0.0, 1.0);
            // Regularize the transfer estimate to suppress the dry notes' own periodic peaks.
            const auto gain = static_cast<float>(band) / (std::norm(source[bin]) + floor);
            work[bin] = (std::conj(source[bin]) * response[bin]) * gain;
        }
        transform.ifft(work.data(), response.data());

        const auto direct = peakIn(-framesForMs(alignmentMs), framesForMs(alignmentMs));
        if (direct.magnitude <= 0.0 || direct.magnitude < 6.0 * surroundingRms(direct.lag))
            return std::nullopt;

        const auto first = direct.lag + framesForMs(shortestDelayMs);
        const auto overlap = std::min(dryFrames, reference.size());
        const auto last = std::min(direct.lag + framesForMs(longestDelayMs),
                                   static_cast<int>(reference.size() - overlap / 2));
        if (last < first)
            return std::nullopt;
        const auto repeat = peakIn(first, last);
        if (repeat.magnitude < 0.12 * direct.magnitude || repeat.magnitude < 5.0 * surroundingRms(repeat.lag))
            return std::nullopt;
        return (repeat.lag - direct.lag) * (1000.0 / analysisRate);
    }

private:
    std::size_t binForHz(double hertz) const
    {
        return static_cast<std::size_t>(hertz * static_cast<double>(size) / analysisRate);
    }

    double magnitudeAt(int lag) const
    {
        const auto index = lag < 0 ? size - static_cast<std::size_t>(-lag) : static_cast<std::size_t>(lag);
        return std::abs(static_cast<double>(response[index].real())) / static_cast<double>(size);
    }

    Peak peakIn(int first, int last) const
    {
        Peak peak;
        for (auto lag = first; lag <= last; ++lag)
            if (const auto magnitude = magnitudeAt(lag); magnitude > peak.magnitude)
                peak = { lag, magnitude };
        return peak;
    }

    double surroundingRms(int lag) const
    {
        constexpr auto guard = framesForMs(3);
        constexpr auto radius = framesForMs(24);
        double squares = 0;
        for (auto offset = guard; offset <= radius; ++offset)
        {
            const auto before = magnitudeAt(lag - offset);
            const auto after = magnitudeAt(lag + offset);
            squares += before * before + after * after;
        }
        return std::sqrt(squares / (2 * (radius - guard + 1)));
    }

    std::size_t size;
    signalsmith::linear::FFT<float> transform;
    std::vector<Complex> source, work, response;
    float floor = 0;
    bool hasSpectrum = false;
};
} // namespace

ToneDelayEstimate estimateToneDelay(const Wave& dry, const ToneReferenceProfile& dryPassage,
                                    const Wave& reference, const ToneReferenceProfile& referencePassage)
{
    auto excitation = analysisChannel(dry.left, dry.rate, dryPassage);
    auto alternate = analysisChannel(dry.right, dry.rate, dryPassage);
    if (energy(alternate) > energy(excitation))
        excitation.swap(alternate);
    const auto left = analysisChannel(reference.left, reference.rate, referencePassage);
    const auto right = analysisChannel(reference.right, reference.rate, referencePassage);
    constexpr auto minimumFrames = analysisRate;
    if (excitation.size() < minimumFrames || left.size() < minimumFrames || energy(excitation) <= 1.0e-8)
        return {};

    DelayResponse response(excitation, left.size());
    return { response.findRepeat(left, excitation.size()), response.findRepeat(right, excitation.size()) };
}
} // namespace cyfrin
