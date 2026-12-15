#pragma once

#include "features/effects/delay/CrossfadingStereoDelay.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
/**
 * @brief Stereo delay with smoothly changing taps and adjustable repeat damping.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class DigitalDelay
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate);
    /// Discard accumulated processing history while retaining prepared storage.
    void reset() noexcept;
    /**
     * @brief Update time, damping, regeneration, modulation, and wet mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param bpm Positive finite tempo in beats per minute for synchronized timing.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, double bpm, bool immediate) noexcept;
    /**
     * @brief Apply tap modulation and feed the damped repeats back per channel.
     * @param input One stereo frame in linear amplitude.
     * @param sendGain Normalized input send in [0, 1]. Zero lets the existing tail decay.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input, float sendGain = 1.0f) noexcept;

private:
    CrossfadingStereoDelay delay;
    StereoLfo motion;
    std::array<OnePole, 2> feedbackFilters;
    Smoother feedback, damping, depth, mix;
    double rate = 48000.0;
    float samplesPerMillisecond = 48.0f;
};
} // namespace cyfrin
