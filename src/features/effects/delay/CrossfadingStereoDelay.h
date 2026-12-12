#pragma once

#include "core/dsp/DelayLine.h"
#include "core/dsp/DelayTapCrossfade.h"
#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
class CrossfadingStereoDelay
{
public:
    void prepare(float samplesPerMillisecond, float initialMilliseconds, float maximumMilliseconds)
    {
        transition.prepare(samplesPerMillisecond, 40.0f);
        setTarget(initialMilliseconds * samplesPerMillisecond, true);
        const auto capacity = static_cast<std::size_t>(maximumMilliseconds * samplesPerMillisecond) + 4;
        for (auto& line : lines)
            line.prepare(capacity);
    }

    void reset() noexcept
    {
        for (auto& line : lines)
            line.reset();
        transition.reset();
    }

    void setTarget(float samples, bool immediate) noexcept
    {
        transition.setTarget(samples, immediate);
    }

    Stereo read(Stereo offsetSamples) noexcept
    {
        transition.beginFrame();
        const auto taps = blendTaps(1.0f, offsetSamples);
        transition.advance();
        return taps;
    }

    template <std::size_t Count>
    std::array<Stereo, Count> readTaps(const std::array<float, Count>& ratios) noexcept
    {
        transition.beginFrame();
        std::array<Stereo, Count> taps;
        for (std::size_t tap = 0; tap < Count; ++tap)
            taps[tap] = blendTaps(ratios[tap], {});
        transition.advance();
        return taps;
    }

    void push(Stereo input) noexcept
    {
        for (std::size_t channel = 0; channel < lines.size(); ++channel)
            lines[channel].push(input[channel]);
    }

private:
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
