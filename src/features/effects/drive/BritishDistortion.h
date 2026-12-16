#pragma once

#include "core/dsp/CausalOversampler.h"

namespace cyfrin
{
/**
 * @brief Oversampled distortion with tightness control and tone-shaped clipping.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class BritishDistortion
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param rate Processing sample rate in Hz.
     * @param mode Prepared ratio for the nonlinear stage.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double rate, OversamplingMode mode = OversamplingMode::high) noexcept;
    /**
     * @brief Update drive, tightness, tone, and output level.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Apply input shaping, nonlinear clipping, and post-stage tone at the configured oversampling rate.
     * @param samples One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        OnePole inputCoupling, preampBandwidth, interstage, tone, outputCoupling;
    };

    std::array<Channel, 2> channels {};
    CausalOversampler oversampler;
    Smoother preampGain, diodeGain, tight, tone, level;
    double internalRate = 192000.0;
    float bandwidthCoefficient = 0.0f;
    float interstageCoefficient = 0.0f;
    float outputCouplingCoefficient = 0.0f;
};
} // namespace cyfrin
