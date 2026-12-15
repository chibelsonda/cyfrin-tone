#pragma once

#include "core/dsp/WahResonator.h"

namespace cyfrin
{
/**
 * @brief Pedal-controlled resonant filter with smooth sweep.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class Wah
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param rate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double rate) noexcept;
    /**
     * @brief Update pedal position.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Apply the resonance at the current pedal-controlled frequency.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;

private:
    WahResonator resonator;
    Smoother frequency;
    double rate = 48000.0;
    float previousPosition = 0.0f;
};
} // namespace cyfrin
