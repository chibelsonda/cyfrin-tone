#pragma once

#include "core/dsp/DspPrimitives.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
/**
 * @brief Tremolo that modulates low and high bands in opposite directions.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class HarmonicTremolo
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate) noexcept;
    /**
     * @brief Update crossover, rate in Hz, depth, and stereo width.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Split the signal and apply opposing gain modulation to the two bands.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;

private:
    StereoLfo lfo;
    Smoother depth, crossover;
    Stereo integrators {};
    double prewarpScale = 0;
};
} // namespace cyfrin
