#pragma once

#include "core/dsp/PeakingFilter.h"

namespace cyfrin
{
/**
 * @brief Smoothed parametric peaking equalizer.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class Equalizer
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param rate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double rate) noexcept;
    /**
     * @brief Update center frequency in Hz, gain in dB, and Q.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Process both channels through the configured peaking stage.
     * @param samples One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo samples) noexcept;
private:
    PeakingFilter filter;
    double rate = 48000;
};
} // namespace cyfrin
