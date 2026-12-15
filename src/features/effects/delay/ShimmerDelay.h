#pragma once

#include "core/dsp/OctaveUp.h"
#include "features/effects/delay/CrossfadingStereoDelay.h"

namespace cyfrin
{
/**
 * @brief Delay that blends pitch-shifted repeats into the feedback loop.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class ShimmerDelay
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
     * @brief Update tempo timing, shifted repeat amount, regeneration, and wet mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param bpm Positive finite tempo in beats per minute for synchronized timing.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, double bpm, bool immediate) noexcept;
    /**
     * @brief Generate the shifted repeat and feed a blend of shifted and unshifted delay back into the line.
     * @param input One stereo frame in linear amplitude.
     * @param sendGain Normalized input send in [0, 1]. Zero lets the existing tail decay.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input, float sendGain = 1.0f) noexcept;

private:
    CrossfadingStereoDelay delay;
    OctaveUp pitch;
    std::array<OnePole, 2> feedbackLow;
    Smoother feedback, shimmer, mix;
    float samplesPerMillisecond = 48.0f;
    float feedbackCoefficient = 0;
};
} // namespace cyfrin
