#pragma once

#include <algorithm>
#include <cmath>

namespace cyfrin
{
/// Crossfade between stable tap positions so an abrupt timing change does not sweep the read head.
class DelayTapCrossfade
{
public:
    /// Set the fade length using the processing rate in samples per ms and a positive duration in ms.
    void prepare(float samplesPerMillisecond, float durationMilliseconds) noexcept
    {
        fadeStep = 1.0f / (durationMilliseconds * samplesPerMillisecond);
    }

    /// Finish the current transition at the latest requested position.
    void reset() noexcept { setTarget(targetTap, true); }

    /// Request a tap age in samples. Snap when immediate. Otherwise queue the change for the next available fade.
    void setTarget(float samples, bool immediate) noexcept
    {
        targetTap = samples;
        if (immediate)
        {
            currentTap = nextTap = targetTap;
            fade = 1.0f;
        }
    }

    /// Promote a completed target and start a queued transition before reading this frame.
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
    /// Interpolate the callback results at the old and new ages. The callback receives an age in samples.
    float read(ReadTap readTap) const noexcept
    {
        const auto current = readTap(currentTap);
        return fade < 1.0f ? std::lerp(current, readTap(nextTap), fade) : current;
    }

    /// Advance the crossfade once after all taps for this sample have been read.
    void advance() noexcept { fade = std::min(1.0f, fade + fadeStep); }

private:
    float currentTap = 0.0f, nextTap = 0.0f, targetTap = 0.0f, fade = 1.0f, fadeStep = 0.0f;
};
} // namespace cyfrin
