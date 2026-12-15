#pragma once

#include "core/dsp/StereoPeakEnvelope.h"

namespace cyfrin
{
/**
 * @brief Downward dynamics expansion with a soft knee and bounded attenuation.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class Expander
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate) noexcept;
    /**
     * @brief Update threshold, knee, ratio, range, attack, and release.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Apply a level-dependent gain below the threshold and limit the reduction to the configured range.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;
    float gainReduction() const noexcept { return reduction.value; }

private:
    StereoPeakEnvelope detector;
    OnePole reduction;
    Smoother threshold, ratio, attack, release, range, knee;
    double rate = 48000.0;
};
} // namespace cyfrin
