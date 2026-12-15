#pragma once

#include "core/parameters/Preset.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace cyfrin
{
/// Linear-amplitude samples for one frame in left, right order.
using Stereo = std::array<float, 2>;

/// Interpolate from the first frame to the second using a normalized mix in [0, 1].
inline Stereo blend(Stereo first, Stereo second, float amount) noexcept
{
    return { std::lerp(first[0], second[0], amount), std::lerp(first[1], second[1], amount) };
}

/// Apply normalized stereo balance in [-1, 1] by attenuating the opposite channel.
inline Stereo applyStereoBalance(Stereo input, float position) noexcept
{
    // A normalized position of -1 favors the left channel, and +1 favors the right.
    return { input[0] * (1.0f - std::max(0.0f, position)), input[1] * (1.0f + std::min(0.0f, position)) };
}

/// Convert amplitude decibels to a linear multiplier using a divisor of 20.
float dbToGain(float decibels) noexcept;
/// One-pole update weight for a positive time constant in ms and sampling rate in Hz.
float timeCoefficient(float milliseconds, double rate) noexcept;
/// One-pole update weight derived from an analog pole at frequency Hz.
float lowpassCoefficient(float frequency, double rate) noexcept;
/// Replace samples with magnitude below 1e-20 with zero.
float keepNormal(float sample) noexcept;

/// One-pole parameter ramp advanced once per processing sample.
struct Smoother
{
    void setImmediate(float value) noexcept { current = target = value; }
    /// Advance to the next ramp value while preventing tiny residual differences from persisting indefinitely.
    float next() noexcept;
    float current = 0, target = 0, coefficient = 0.005f;
};

/// Single-state recursive low-pass or envelope accumulator.
struct OnePole
{
    /// Apply input weight in [0, 1] to the difference between the sample and the current state.
    float process(float input, float coefficient) noexcept;
    float value = 0;
};

/// One-stage lattice with orthogonal scattering when the squared reflection and transmission coefficients sum to one.
struct AllPassLattice
{
    /// Scatter one sample between the output and the stored state.
    float process(float input, float reflection, float transmission) noexcept
    {
        // Orthogonal scattering preserves energy while the poles move.
        const auto output = reflection * input + transmission * memory;
        memory = keepNormal(transmission * input - reflection * memory);
        return output;
    }

    float memory = 0;
};

/// Read an engineering-unit value by its stable parameter index. Callers provide a complete parameter snapshot.
inline float param(const Values& values, Param id) noexcept { return values[index(id)]; }
/// Set the target and optionally snap the current value to it.
inline void update(Smoother& smoother, float value, bool immediate) noexcept
{
    smoother.target = value;
    if (immediate)
        smoother.setImmediate(value);
}
/// Set a one-pole time constant in milliseconds at the given sample rate in Hz.
inline void setSpeed(Smoother& smoother, float milliseconds, double rate) noexcept
{
    smoother.coefficient = timeCoefficient(milliseconds, rate);
}

/**
 * @brief Return the effective amount over threshold through a quadratic knee.
 * @param above Signed dB relative to threshold.
 * @param halfKnee Positive half-width of the transition in dB.
 */
inline float softKneeOverage(float above, float halfKnee) noexcept
{
    const auto knee = std::clamp(above + halfKnee, 0.0f, 2.0f * halfKnee);
    return knee * knee / (4.0f * halfKnee) + std::max(0.0f, above - halfKnee);
}

/// Apply the bounded rational soft-clipping curve to a linear-amplitude sample.
inline float saturate(float value) noexcept
{
    const auto limited = std::clamp(value, -3.0f, 3.0f);
    const auto square = limited * limited;
    return limited * (27.0f + square) / (27.0f + 9.0f * square);
}
} // namespace cyfrin
