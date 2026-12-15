#pragma once

#include "core/dsp/DspPrimitives.h"
#include "core/dsp/StateVariableFilter.h"

namespace cyfrin
{
/**
 * @brief Overdrive that emphasizes a selectable midrange focus.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class MidBoostOverdrive
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param rate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double rate) noexcept;
    /**
     * @brief Update drive, mids, focus frequency, and output level.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Shape the midrange around the clipping stage and set the output level.
     * @param samples One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        StateVariableFilter<float> midBand;
        OnePole dc;
        double lastInput = 0.0;
        double lastIntegral = 0.0;
    };

    std::array<Channel, 2> channels {};
    Smoother drive, focus, mids, level;
    double sampleRate = 48000.0;
    float dcCoefficient = 0.0f;
};
} // namespace cyfrin
