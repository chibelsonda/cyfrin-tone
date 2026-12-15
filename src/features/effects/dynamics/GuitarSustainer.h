#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
/**
 * @brief Level-dependent boost with a floor and bloom control.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class GuitarSustainer
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param rate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double rate) noexcept;
    /**
     * @brief Update amount, bloom, floor, and output level.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Track the input envelope to raise quieter notes and return the adjusted frame.
     * @param samples One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo samples) noexcept;
    float gainBoost() const noexcept { return boostDb; }

private:
    OnePole envelope, lift;
    Smoother sustain, bloom, floor, level;
    double sampleRate = 48000.0;
    float peakRelease = 0.0f, liftRelease = 0.0f;
    float boostDb = 0.0f;
};
} // namespace cyfrin
