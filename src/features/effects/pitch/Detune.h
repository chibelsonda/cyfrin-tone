#pragma once

#include "core/dsp/GranularPitchShift.h"

namespace cyfrin
{
/**
 * @brief Stereo doubling with upward and downward shifts around the input pitch.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class Detune
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate);
    /**
     * @brief Update detuning in cents, stereo width, and wet mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Render the two detuned voices and place their blend in stereo.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;

private:
    GranularPitchShift lower, upper;
    Smoother width, mix;
};
} // namespace cyfrin
