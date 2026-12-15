#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
/**
 * @brief Stereo balance and mono-to-stereo panning.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class StereoBalance
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate) noexcept;
    /**
     * @brief Update balance position.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Apply channel balance according to the output layout.
     * @param input One stereo frame in linear amplitude.
     * @param stereoOutput Whether the output follows stereo balance behavior.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input, bool stereoOutput) noexcept;

private:
    float current = 0.0f, target = 0.0f;
    float step = 0.0f;
};
} // namespace cyfrin
