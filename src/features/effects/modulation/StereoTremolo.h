#pragma once

#include "core/dsp/DspPrimitives.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
/**
 * @brief Stereo tremolo with a selectable oscillator shape.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class StereoTremolo
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate) noexcept;
    /**
     * @brief Update rate in Hz, depth, waveform, and stereo width.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Use the oscillator to scale each channel independently.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;

private:
    StereoLfo lfo;
    Smoother depth, shape;
};
} // namespace cyfrin
