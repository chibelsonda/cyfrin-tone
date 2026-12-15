#pragma once

#include "core/dsp/ButterworthFilter.h"

namespace cyfrin
{
/**
 * @brief Selectable-slope filter that attenuates frequencies below cutoff.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class HighPassFilter
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param rate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double rate) noexcept;
    /**
     * @brief Update cutoff in Hz and slope.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Run the configured high-pass cascade on the stereo frame.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept { return filter.process(input); }

private:
    ButterworthFilter<PassBand::high> filter;
};
} // namespace cyfrin
