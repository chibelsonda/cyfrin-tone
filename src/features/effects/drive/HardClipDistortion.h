#pragma once

#include "core/dsp/ButterworthFilter.h"

namespace cyfrin
{
/**
 * @brief Hard-clipping drive with a variable asymmetric threshold and output filter.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class HardClipDistortion
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param rate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double rate) noexcept;
    /**
     * @brief Update drive, asymmetry, filter, and output level.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Apply hard clipping and filter the resulting harmonics.
     * @param samples One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        OnePole inputCoupling, outputCoupling;
        float previous = 0.0f;
    };

    std::array<Channel, 2> channels {};
    ButterworthFilter<PassBand::low> filter;
    Smoother drive, asymmetry, level;
    float inputCoefficient = 0.0f;
    float outputCoefficient = 0.0f;
};
} // namespace cyfrin
