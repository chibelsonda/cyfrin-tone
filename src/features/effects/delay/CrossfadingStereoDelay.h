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

    void reset() noexcept
    {
        for (auto& line : lines)
            line.reset();
        setTarget(targetTap, true);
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
        beginRead();
        const auto taps = blendTaps(1.0f, offsetSamples);
        fade = std::min(1.0f, fade + fadeStep);
        return taps;
    }

    template <std::size_t Count>
    std::array<Stereo, Count> readTaps(const std::array<float, Count>& ratios) noexcept
    {
        beginRead();
        std::array<Stereo, Count> taps;
        for (std::size_t tap = 0; tap < Count; ++tap)
            taps[tap] = blendTaps(ratios[tap], {});
        fade = std::min(1.0f, fade + fadeStep);
        return taps;
    }

    void push(Stereo input) noexcept
    {
        for (std::size_t channel = 0; channel < lines.size(); ++channel)
            lines[channel].push(input[channel]);
    }

private:
    void beginRead() noexcept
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
    }

    Stereo blendTaps(float ratio, Stereo offsetSamples) const noexcept
    {
        Stereo taps;
        for (std::size_t channel = 0; channel < lines.size(); ++channel)
        {
            const auto offset = offsetSamples[channel];
            auto tap = lines[channel].readCubic(currentTap * ratio + offset);
            if (fade < 1.0f)
                tap = std::lerp(tap, lines[channel].readCubic(nextTap * ratio + offset), fade);
            taps[channel] = tap;
        }
        return taps;
    }

    std::array<DelayLine, 2> lines;
    float currentTap = 0, nextTap = 0, targetTap = 0, fade = 1, fadeStep = 0;
};
} // namespace cyfrin
