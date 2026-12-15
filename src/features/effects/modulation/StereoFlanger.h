#pragma once

#include "core/dsp/DelayLine.h"
#include "core/dsp/DspPrimitives.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
/**
 * @brief Short swept stereo delay with adjustable recirculation.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class StereoFlanger
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate);
    /**
     * @brief Update rate in Hz, depth, stereo width, regeneration, and wet mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Run the short feedback delay and mix the modulated comb with dry audio.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;

private:
    std::array<DelayLine, 2> lines;
    std::array<OnePole, 2> feedbackFilter, lowCut;
    StereoLfo lfo;
    Smoother depth, feedback, mix;
    float samplesPerMillisecond = 48.0f, feedbackCoefficient = 0, lowCutCoefficient = 0;
};
} // namespace cyfrin
