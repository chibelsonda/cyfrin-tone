#pragma once

#include "core/parameters/Preset.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace cyfrin
{
using Stereo = std::array<float, 2>;

inline Stereo blend(Stereo first, Stereo second, float amount) noexcept
{
    return { std::lerp(first[0], second[0], amount), std::lerp(first[1], second[1], amount) };
}

inline Stereo applyStereoBalance(Stereo input, float position) noexcept
{
    // A normalized position of -1 favors the left channel, and +1 favors the right.
    return { input[0] * (1.0f - std::max(0.0f, position)), input[1] * (1.0f + std::min(0.0f, position)) };
}

float dbToGain(float decibels) noexcept;
float timeCoefficient(float milliseconds, double rate) noexcept;
float lowpassCoefficient(float frequency, double rate) noexcept;
float keepNormal(float sample) noexcept;

struct Smoother
{
    void setImmediate(float value) noexcept { current = target = value; }
    float next() noexcept;
    float current = 0, target = 0, coefficient = 0.005f;
};

struct OnePole
{
    float process(float input, float coefficient) noexcept;
    float value = 0;
};

struct AllPassLattice
{
    float process(float input, float reflection, float transmission) noexcept
    {
        // Orthogonal scattering preserves energy while the poles move.
        const auto output = reflection * input + transmission * memory;
        memory = keepNormal(transmission * input - reflection * memory);
        return output;
    }

    float memory = 0;
};

inline float param(const Values& values, Param id) noexcept { return values[index(id)]; }
inline void update(Smoother& smoother, float value, bool immediate) noexcept
{
    smoother.target = value;
    if (immediate)
        smoother.setImmediate(value);
}
inline void setSpeed(Smoother& smoother, float milliseconds, double rate) noexcept
{
    smoother.coefficient = timeCoefficient(milliseconds, rate);
}

inline float softKneeOverage(float above, float halfKnee) noexcept
{
    const auto knee = std::clamp(above + halfKnee, 0.0f, 2.0f * halfKnee);
    return knee * knee / (4.0f * halfKnee) + std::max(0.0f, above - halfKnee);
}

inline float saturate(float value) noexcept
{
    const auto limited = std::clamp(value, -3.0f, 3.0f);
    const auto square = limited * limited;
    return limited * (27.0f + square) / (27.0f + 9.0f * square);
}
} // namespace cyfrin
