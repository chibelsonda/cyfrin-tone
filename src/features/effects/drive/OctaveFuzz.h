#pragma once

#include "core/dsp/CausalOversampler.h"

namespace cyfrin
{
/**
 * @brief Oversampled nonlinear octave-up fuzz.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class OctaveFuzz
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param rate Processing sample rate in Hz.
     * @param mode Prepared ratio for the nonlinear stage.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double rate, OversamplingMode mode = OversamplingMode::standard) noexcept;
    /**
     * @brief Update drive, octave blend, tone, and output level.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Blend the octave-generating shape with the fuzz signal and apply tone shaping.
     * @param samples One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        OnePole inputCoupling, rectifierInput, rectifierCoupling, tone, outputCoupling;
    };

    std::array<Channel, 2> channels {};
    CausalOversampler oversampler;
    Smoother fuzz, octave, tone, level;
    double sampleRate = 48000.0;
    float inputCoefficient = 0.0f, rectifierCoefficient = 0.0f;
    float rectifierDcCoefficient = 0.0f, outputCoefficient = 0.0f;
};
} // namespace cyfrin
