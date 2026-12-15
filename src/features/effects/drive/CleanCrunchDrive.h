#pragma once

#include "core/dsp/CausalOversampler.h"

namespace cyfrin
{
/**
 * @brief Oversampled overdrive with adjustable clipping headroom.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class CleanCrunchDrive
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param rate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double rate) noexcept;
    /**
     * @brief Update drive, headroom, tone, and output level.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Shape the signal through the headroom-dependent clipping stage.
     * @param samples One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        OnePole inputCoupling, feedbackBass, outputCoupling, toneLow;
    };

    std::array<Channel, 2> channels {};
    CausalOversampler oversampler;
    Smoother drive, headroom, tone, level;
    float inputCoefficient = 0.0f, feedbackCoefficient = 0.0f;
    float outputCoefficient = 0.0f, toneCoefficient = 0.0f;
};
} // namespace cyfrin
