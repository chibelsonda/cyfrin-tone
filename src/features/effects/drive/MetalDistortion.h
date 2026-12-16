#pragma once

#include "core/dsp/CausalOversampler.h"
#include "core/dsp/PeakingFilter.h"

namespace cyfrin
{
/**
 * @brief Oversampled high-gain drive with an adjustable mid scoop.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class MetalDistortion
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @param mode Prepared ratio for the nonlinear stage.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate, OversamplingMode mode = OversamplingMode::high) noexcept;
    /**
     * @brief Update drive, tightness, edge, scoop gain and frequency, and output level.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Shape the input bass and clip before applying the scoop.
     * @param samples One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        StateVariableFilter<float> inputFilter;
        OnePole emphasis, interstage, edge, outputCoupling;
        float outputStage = 0.0f;
    };

    std::array<Channel, 2> channels {};
    CausalOversampler oversampler;
    PeakingFilter scoop;
    Smoother drive, tight, edge, level;
    double rate = 48000.0;
    float emphasisCoefficient = 0.0f, interstageCoefficient = 0.0f;
    float outputCoefficient = 0.0f, slewStep = 0.0f;
};
} // namespace cyfrin
