#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
/**
 * @brief Mid/side width adjustment with a smoothed control.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class StereoWidth
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate) noexcept;
    /**
     * @brief Update width amount.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Scale the side component and reconstruct the two channels.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;

private:
    Smoother adjustment;
};
} // namespace cyfrin
