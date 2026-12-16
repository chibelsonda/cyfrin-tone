#pragma once

#include "core/dsp/CausalOversampler.h"
#include "core/dsp/PeakingStage.h"

namespace cyfrin
{
/**
 * @brief Oversampled distortion with bass tightening and post-clip contour.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class ModernDistortion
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
     * @brief Update drive, tightness, contour, presence, and output level.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Apply the shaped high-gain clipping stage and output contour.
     * @param samples One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        StateVariableFilter<float> crossover;
        OnePole interstage, presenceLow, outputCoupling;
    };

    std::array<Channel, 2> channels {};
    CausalOversampler oversampler;
    PeakingStage contour;
    Smoother drive, crossover, bassLevel, presence, level;
    double internalRate = 192000.0;
    float interstageCoefficient = 0.0f;
    float presenceCoefficient = 0.0f;
    float outputCoefficient = 0.0f;
};
} // namespace cyfrin
