#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace cyfrin
{
/**
 * @brief Return a two-millisecond edge fade in samples, bounded by half the loop length.
 * @param sampleRate Processing rate in Hz.
 * @param length Loop length in sample frames.
 */
inline int loopFadeFrames(double sampleRate, std::int64_t length) noexcept
{
    return static_cast<int>(std::min<std::int64_t>(std::lround(sampleRate * 0.002), length / 2));
}

/// Return the raised-cosine gain at a sample position inside the loop. The middle of the loop stays at unity.
inline float loopEdgeGain(std::int64_t position, std::int64_t length, int fadeFrames) noexcept
{
    const auto distance = std::min(position, length - 1 - position);
    if (distance >= fadeFrames)
        return 1.0f;
    const auto angle = std::numbers::pi_v<float> * static_cast<float>(distance) / static_cast<float>(fadeFrames);
    return 0.5f * (1.0f - std::cos(angle));
}
} // namespace cyfrin
