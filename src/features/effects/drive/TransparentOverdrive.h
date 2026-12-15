#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
/**
 * @brief Soft drive with adjustable clean blend and tone.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class TransparentOverdrive
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param rate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double rate) noexcept;
    /**
     * @brief Update gain, blend, tone, and output level.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Mix the clipped component with the dry input before applying the final gain.
     * @param samples One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        double previousInput = 0.0;
        double previousIntegral = 0.0;
        OnePole dc, low;
    };
    std::array<Channel, 2> channels {};
    Smoother drive, treble, blend, level;
    float dcCoefficient = 0.0f, lowCoefficient = 0.0f;
};
} // namespace cyfrin
