#pragma once

#include "core/dsp/ResonantStage.h"

namespace cyfrin
{
/**
 * @brief Resonant filter with selectable response and a dry/wet control.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class ResonantFilter
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param rate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double rate) noexcept;
    /**
     * @brief Update frequency in Hz, resonance, response mode, and wet mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Render the selected resonant response and blend it with dry audio.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;

private:
    ResonantStage stage;
    Smoother frequency, damping, low, band, high, mix;
    double rate = 48000.0;
    float previousFrequency = 0.0f;
};
} // namespace cyfrin
