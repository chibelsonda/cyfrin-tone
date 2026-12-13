#pragma once

#include "core/dsp/DspPrimitives.h"

#include <cmath>

namespace cyfrin
{
inline float envelopeSensitivityGain(float sensitivity) noexcept
{
    // Full opening moves from -6 to -42 dBFS over the control's range.
    return dbToGain(6.0f + 0.36f * sensitivity);
}

class StereoPeakEnvelope
{
public:
    void reset() noexcept { level = 0.0f; }

    void prepare(double sampleRate) noexcept
    {
        rate = sampleRate;
        level = attackMs = releaseMs = 0.0f;
    }

    void configure(float attackTime, float releaseTime) noexcept
    {
        if (attackTime != attackMs)
        {
            attackMs = attackTime;
            attack = timeCoefficient(attackMs, rate);
        }
        if (releaseTime != releaseMs)
        {
            releaseMs = releaseTime;
            release = timeCoefficient(releaseMs, rate);
        }
    }

    float process(Stereo input) noexcept
    {
        return processPeak(std::max(std::abs(input[0]), std::abs(input[1])));
    }

    float processPeak(float peak) noexcept
    {
        level = keepNormal(level + (peak - level) * (peak > level ? attack : release));
        return level;
    }

private:
    double rate = 48000.0;
    float level = 0.0f;
    float attackMs = 0.0f, releaseMs = 0.0f;
    float attack = 0.0f, release = 0.0f;
};
} // namespace cyfrin
