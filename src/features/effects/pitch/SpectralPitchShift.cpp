#include "features/effects/pitch/SpectralPitchShift.h"

#include <cmath>

namespace cyfrin
{
void SpectralPitchShift::prepare(double sampleRate)
{
    prepareFrames(sampleRate);
    const auto count = inputBandCount();
    energy.resize(count);
    rotation.resize(count);
    lastRotation.resize(count);
    lastBands.resize(count);
    shifted.resize(outputBandCount());
    peaks.reserve(count / 2);
    reset();
}

void SpectralPitchShift::reset() noexcept
{
    resetFrames();
    std::ranges::fill(lastBands, Band {});
    std::ranges::fill(lastRotation, Complex {});
}

SpectralPitchShift::Output SpectralPitchShift::process(Stereo input, float ratio) noexcept
{
    nextRatio = ratio;
    return processFrame(input);
}

SpectralPitchShift::Complex SpectralPitchShift::previousRotation(int peak) const noexcept
{
    for (const auto nearby : { 0, -1, 1, -2, 2 })
    {
        const auto bin = peak + nearby;
        if (bin > 0 && bin < static_cast<int>(lastRotation.size()) && lastRotation[static_cast<std::size_t>(bin)] != Complex {})
            return lastRotation[static_cast<std::size_t>(bin)];
    }
    return { 1.0f, 0.0f };
}

bool SpectralPitchShift::renderSpectrum(std::span<Band> frameBands) noexcept
{
    findPeaks(frameBands, energy, peaks);
    std::ranges::fill(rotation, Complex {});
    std::ranges::fill(shifted, Band {});
    const auto binPhase = radiansPerBin();
    const auto nyquist = static_cast<int>(outputBandCount());
    auto first = 1;
    for (std::size_t i = 0; i < peaks.size(); ++i)
    {
        const auto peak = peaks[i];
        const auto bin = static_cast<std::size_t>(peak);
        const auto advance = phaseAdvance(frameBands[bin], lastBands[bin], binPhase * static_cast<float>(peak));
        const auto delta = (frameRatio - 1.0f) * advance;
        const auto phase = std::arg(previousRotation(peak)) + delta;
        rotation[bin] = std::polar(1.0f, phase);

        // Shift each peak and its surrounding bins by the same amount to preserve their relative phase.
        const auto last = i + 1 < peaks.size() ? (peak + peaks[i + 1]) / 2 + 1 : static_cast<int>(energy.size() - 1);
        for (auto j = first; j < last; ++j)
        {
            const auto target = static_cast<float>(j) + delta / binPhase;
            const auto lower = static_cast<int>(std::floor(target));
            const auto fraction = target - static_cast<float>(lower);
            const auto& sample = frameBands[static_cast<std::size_t>(j)];
            const auto add = [&](int destination, float weight)
            {
                if (destination > 0 && destination < nyquist)
                {
                    auto& outputBand = shifted[static_cast<std::size_t>(destination)];
                    const auto gain = rotation[bin] * weight;
                    outputBand.left += sample.left * gain;
                    outputBand.right += sample.right * gain;
                }
            };
            add(lower, 1.0f - fraction);
            add(lower + 1, fraction);
        }
        first = last;
    }

    std::copy_n(frameBands.begin(), lastBands.size(), lastBands.begin());
    std::ranges::copy(shifted, frameBands.begin());
    lastRotation.swap(rotation);
    return true;
}

} // namespace cyfrin
