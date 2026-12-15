#pragma once

#include "core/dsp/DelayLine.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
/**
 * @brief Stereo pitch vibrato obtained by moving short delay taps.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class StereoVibrato
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate);
    /**
     * @brief Update rate in Hz, depth, and stereo width.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Read the modulated taps as the pitch-shifted output.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;

private:
    std::array<DelayLine, 2> lines;
    StereoLfo lfo;
    Smoother depth;
    float samplesPerMillisecond = 48.0f;
};
} // namespace cyfrin
