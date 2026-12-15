#pragma once

#include "features/effects/pitch/SpectralPitchShift.h"

namespace cyfrin
{
/**
 * @brief Spectral pitch shifter that preserves the dry reference delay.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class PolyphonicPitch
{
public:
    static constexpr std::size_t latencyFor(double rate) noexcept { return SpectralPitchShift::latencyFor(rate); }
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate);
    /// Clear the spectral shifter history and aligned dry delay.
    void reset() noexcept { shifter.reset(); }
    /**
     * @brief Update shift interval and wet mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Advance the spectral shifter and select the aligned blend.
     * @param input One stereo frame in linear amplitude.
     * @param enabled Normalized effect engagement in [0, 1].
     * @return The latency-aligned stereo blend.
     */
    Stereo process(Stereo input, float enabled) noexcept;

private:
    SpectralPitchShift shifter;
    Smoother ratio, mix;
};
} // namespace cyfrin
