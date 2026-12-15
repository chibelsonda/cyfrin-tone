#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
/**
 * @brief Soft-clipping drive with a body control and post-shaping tone.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class BluesOverdrive
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param rate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double rate) noexcept;
    /**
     * @brief Update gain, body, tone, and output level.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Shape each channel and blend its low-frequency body with the clipped signal.
     * @param samples One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        OnePole coupling, body, envelope, dc, tone;
        float previousInput = 0.0f;
        float previousMagnitude = 1.0f;
    };

    std::array<Channel, 2> channels {};
    Smoother drive, body, tone, level;
    double sampleRate = 48000.0;
    float couplingCoefficient = 0.0f, bodyCoefficient = 0.0f, dcCoefficient = 0.0f;
    float attack = 0.0f, release = 0.0f;
};
} // namespace cyfrin
