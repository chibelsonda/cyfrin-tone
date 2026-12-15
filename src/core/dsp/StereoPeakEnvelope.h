#pragma once

#include "core/dsp/DspPrimitives.h"

#include <cmath>

namespace cyfrin
{
/// Convert the detector sensitivity control into a linear amplitude multiplier.
inline float envelopeSensitivityGain(float sensitivity) noexcept
{
    // Full opening moves from -6 to -42 dBFS over the control's range.
    return dbToGain(6.0f + 0.36f * sensitivity);
}

/// Stereo-linked peak detector with independent attack and release time constants.
class StereoPeakEnvelope
{
public:
    void reset() noexcept { level = 0.0f; }

    /// Initialize the detector at the sample rate in Hz and clear its current level.
    void prepare(double sampleRate) noexcept
    {
        rate = sampleRate;
        level = attackMs = releaseMs = 0.0f;
    }

    /// Convert attack and release times in ms to per-sample detector weights.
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

    /// Track the larger absolute channel sample and return the linear envelope.
    float process(Stereo input) noexcept
    {
        return processPeak(std::max(std::abs(input[0]), std::abs(input[1])));
    }

    /// Track a non-negative linear peak and return the updated envelope.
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
