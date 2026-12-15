#pragma once

#include "core/dsp/GranularPitchShift.h"

namespace cyfrin
{
/**
 * @brief Granular pitch shifter with a fixed semitone interval and fine adjustment.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class PitchShifter
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate);
    /**
     * @brief Update semitones, cents, and wet mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Render the shifted grains and blend their output with the input.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;

private:
    GranularPitchShift shifter;
    Smoother mix;
};
} // namespace cyfrin
