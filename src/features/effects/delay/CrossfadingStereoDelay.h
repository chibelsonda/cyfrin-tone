#pragma once

#include "core/dsp/DelayLine.h"
#include "core/dsp/DspPrimitives.h"

#include <cmath>

namespace cyfrin
{
class CrossfadingStereoDelay
{
public:
    void prepare(float samplesPerMillisecond, float initialMilliseconds, float maximumMilliseconds)
    {
        fadeStep = 1.0f / (40.0f * samplesPerMillisecond);
        setTarget(initialMilliseconds * samplesPerMillisecond, true);
        const auto capacity = static_cast<std::size_t>(maximumMilliseconds * samplesPerMillisecond) + 4;
        for (auto& line : lines)
            line.prepare(capacity);
    }

    void setTarget(float samples, bool immediate) noexcept
    {
        targetTap = samples;
        if (immediate)
        {
            currentTap = nextTap = targetTap;
            fade = 1;
        }
    }

    Stereo read(Stereo offsetSamples) noexcept
    {
        if (fade >= 1.0f)
        {
            currentTap = nextTap;
            if (nextTap != targetTap)
            {
                nextTap = targetTap;
                fade = 0;
            }
        }

        Stereo taps;
        for (std::size_t channel = 0; channel < lines.size(); ++channel)
        {
            const auto offset = offsetSamples[channel];
            auto tap = lines[channel].readCubic(currentTap + offset);
            if (fade < 1.0f)
                tap = std::lerp(tap, lines[channel].readCubic(nextTap + offset), fade);
            taps[channel] = tap;
        }
        fade = std::min(1.0f, fade + fadeStep);
        return taps;
    }

    void push(Stereo input) noexcept
    {
        for (std::size_t channel = 0; channel < lines.size(); ++channel)
            lines[channel].push(input[channel]);
    }

private:
    std::array<DelayLine, 2> lines;
    float currentTap = 0, nextTap = 0, targetTap = 0, fade = 1, fadeStep = 0;
};
} // namespace cyfrin
