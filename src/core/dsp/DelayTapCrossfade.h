#pragma once

#include <algorithm>
#include <cmath>

namespace cyfrin
{
class DelayTapCrossfade
{
public:
    void prepare(float samplesPerMillisecond, float durationMilliseconds) noexcept
    {
        fadeStep = 1.0f / (durationMilliseconds * samplesPerMillisecond);
    }

    void reset() noexcept { setTarget(targetTap, true); }

    void setTarget(float samples, bool immediate) noexcept
    {
        targetTap = samples;
        if (immediate)
        {
            currentTap = nextTap = targetTap;
            fade = 1.0f;
        }
    }

    void beginFrame() noexcept
    {
        if (fade >= 1.0f)
        {
            currentTap = nextTap;
            if (nextTap != targetTap)
            {
                nextTap = targetTap;
                fade = 0.0f;
            }
        }
    }

    template<typename ReadTap>
    float read(ReadTap readTap) const noexcept
    {
        const auto current = readTap(currentTap);
        return fade < 1.0f ? std::lerp(current, readTap(nextTap), fade) : current;
    }

    void advance() noexcept { fade = std::min(1.0f, fade + fadeStep); }

private:
    float currentTap = 0.0f, nextTap = 0.0f, targetTap = 0.0f, fade = 1.0f, fadeStep = 0.0f;
};
} // namespace cyfrin
