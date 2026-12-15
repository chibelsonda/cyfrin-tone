#pragma once

#include "core/dsp/DelayLine.h"
#include "core/dsp/DelayTapCrossfade.h"
#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
/// Two prepared delay lines sharing a single frame-synchronous tap transition.
class CrossfadingStereoDelay
{
public:
    /**
     * @brief Allocate both histories and prepare the tap transition.
     * @param samplesPerMillisecond Conversion from time to samples.
     * @param initialMilliseconds Initial tap age in ms.
     * @param maximumMilliseconds Maximum tap age including modulation offsets in ms.
     */
    void prepare(float samplesPerMillisecond, float initialMilliseconds, float maximumMilliseconds)
    {
        transition.prepare(samplesPerMillisecond, 40.0f);
        setTarget(initialMilliseconds * samplesPerMillisecond, true);
        const auto capacity = static_cast<std::size_t>(maximumMilliseconds * samplesPerMillisecond) + 4;
        for (auto& line : lines)
            line.prepare(capacity);
    }

    /// Discard captured delay history and finish the current tap transition.
    void reset() noexcept
    {
        for (auto& line : lines)
            line.reset();
        transition.reset();
    }

    /// Set the base age in samples. Snapshot loads can apply it immediately.
    void setTarget(float samples, bool immediate) noexcept
    {
        transition.setTarget(samples, immediate);
    }

    /// Read one tap per channel with fractional offsets in samples and advance the shared transition once.
    Stereo read(Stereo offsetSamples) noexcept
    {
        transition.beginFrame();
        const auto taps = blendTaps(1.0f, offsetSamples);
        transition.advance();
        return taps;
    }

    template <std::size_t Count>
    /// Read several taps at ratios of the base delay time while advancing the transition only once.
    std::array<Stereo, Count> readTaps(const std::array<float, Count>& ratios) noexcept
    {
        transition.beginFrame();
        std::array<Stereo, Count> taps;
        for (std::size_t tap = 0; tap < Count; ++tap)
            taps[tap] = blendTaps(ratios[tap], {});
        transition.advance();
        return taps;
    }

    /// Append one stereo frame after reading all taps for that sample.
    void push(Stereo input) noexcept
    {
        for (std::size_t channel = 0; channel < lines.size(); ++channel)
            lines[channel].push(input[channel]);
    }

private:
    /// Read both sides of the transition with cubic interpolation, a tap ratio, and per-channel fractional offsets in samples.
    Stereo blendTaps(float ratio, Stereo offsetSamples) const noexcept
    {
        Stereo taps;
        for (std::size_t channel = 0; channel < lines.size(); ++channel)
        {
            const auto offset = offsetSamples[channel];
            taps[channel] = transition.read([&line = lines[channel], ratio, offset](float tap)
            {
                return line.readCubic(tap * ratio + offset);
            });
        }
        return taps;
    }

    std::array<DelayLine, 2> lines;
    DelayTapCrossfade transition;
};
} // namespace cyfrin
