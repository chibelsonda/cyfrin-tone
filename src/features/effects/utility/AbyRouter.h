#pragma once

#include <array>

namespace cyfrin
{
/// Select branch A, branch B, or the blend of both branches.
enum class AbyMode { a, b, both };
inline constexpr std::array abyModes { AbyMode::a, AbyMode::b, AbyMode::both };
inline constexpr std::array abyModeNames { "A", "B", "Y" };

constexpr AbyMode abyModeFor(float value) noexcept
{
    return value < 0.5f ? AbyMode::a : value < 1.5f ? AbyMode::b : AbyMode::both;
}

/**
 * @brief Smoothed position control for selecting either branch or blending both.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class AbyRouter
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate) noexcept;
    /// Select the target mode. Immediate selection snaps the mixer weights.
    void configure(AbyMode mode, bool immediate) noexcept;
    /// Advance the transition and return the normalized branch B weight for the requested Y blend.
    float position(float blend) noexcept;
    /// Read the current normalized branch B weight without advancing the transition.
    float currentPosition(float blend) const noexcept;

private:
    AbyMode selected = AbyMode::both;
    float bWeight = 0.0f, blendWeight = 1.0f;
    unsigned fadeSamples = 1, remaining = 0;
};
} // namespace cyfrin
