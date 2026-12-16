#pragma once

#include "core/dsp/DspPrimitives.h"
#include "core/dsp/DelayLine.h"

namespace cyfrin
{
/**
 * @brief Stereo hall reverb built from a recirculating delay network.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class Hall
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param rate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double rate);
    /// Invalidate delay and filter history while retaining the prepared delay storage and controls.
    void reset() noexcept;
    /**
     * @brief Update decay in seconds, damping, and wet mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Recirculate damped taps to build a stereo late field.
     * @param samples One stereo frame in linear amplitude.
     * @param sendGain Normalized input send. Zero leaves the existing decay audible.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo samples, float sendGain = 1.0f) noexcept;
private:
    std::array<DelayLine, 8> lines;
    std::array<DelayLine, 4> diffusers;
    std::array<DelayLine, 2> predelay;
    std::array<OnePole, 8> damping, dc;
    std::array<float, 8> lengths {};
    std::array<float, 4> diffuserLengths {};
    std::array<Smoother, 8> decay;
    Smoother dampingCoefficient, mix;
    float lowCoefficient = 0;
    double rate = 48000;
};
} // namespace cyfrin
