#pragma once

#include "core/dsp/GranularPitchShift.h"

namespace cyfrin
{
/**
 * @brief Pitch shifter with an expression-controlled position between heel and toe settings.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class ExpressionPitch
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate);
    /**
     * @brief Update heel and toe intervals, expression position, and wet mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Map the pedal position to a pitch ratio and render the blended shifted voice.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;

private:
    GranularPitchShift shifter;
    Smoother ratio, mix;
};
} // namespace cyfrin
