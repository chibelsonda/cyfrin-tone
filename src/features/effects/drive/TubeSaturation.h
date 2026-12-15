#pragma once

#include "core/dsp/CausalOversampler.h"

namespace cyfrin
{
/**
 * @brief Oversampled tube-style saturation with dynamic sag.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class TubeSaturation
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param rate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double rate) noexcept;
    /**
     * @brief Update drive, bias, sag, tone, and output level.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Update the sag response and shape the channel through biased saturation.
     * @param samples One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        OnePole inputCoupling, supplyLoad, tone, outputCoupling;
    };

    std::array<Channel, 2> channels {};
    CausalOversampler oversampler;
    Smoother drive, bias, sag, tone, level;
    double sampleRate = 48000.0;
    float inputCoefficient = 0.0f, outputCoefficient = 0.0f;
    float supplyAttack = 0.0f, supplyRecovery = 0.0f;
};
} // namespace cyfrin
