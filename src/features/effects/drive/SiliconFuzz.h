#pragma once

#include "core/dsp/CausalOversampler.h"

namespace cyfrin
{
/**
 * @brief Oversampled fuzz with variable clipping bias.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class SiliconFuzz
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
     * @brief Update drive, bias, tone, and output level.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Shift the clipping response with bias and smooth the fuzz output.
     * @param samples One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        OnePole inputCoupling, baseCoupling, biasCharge, tone, outputCoupling;
    };

    std::array<Channel, 2> channels {};
    CausalOversampler oversampler;
    Smoother fuzz, bias, tone, level;
    double sampleRate = 48000.0;
    float inputCoefficient = 0.0f, baseCoefficient = 0.0f, outputCoefficient = 0.0f;
    float chargeAttack = 0.0f, chargeRelease = 0.0f;
};
} // namespace cyfrin
