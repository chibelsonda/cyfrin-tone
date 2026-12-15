#pragma once

#include "features/effects/delay/CrossfadingStereoDelay.h"

namespace cyfrin
{
/**
 * @brief Alternating stereo echo with a switchable starting side.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class PingPongDelay
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate);
    /// Discard stored repeats and clear the two cross-feedback filters.
    void reset() noexcept;
    /**
     * @brief Update tempo timing, regeneration, the first repeat side, and wet mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param bpm Positive finite tempo in beats per minute for synchronized timing.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, double bpm, bool immediate) noexcept;
    /**
     * @brief Fold the send to mono and cross-feed the filtered returns so successive repeats alternate sides.
     * @param input One stereo frame in linear amplitude.
     * @param sendGain Normalized input send in [0, 1]. Zero lets the existing tail decay.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input, float sendGain = 1.0f) noexcept;

private:
    CrossfadingStereoDelay delay;
    std::array<OnePole, 2> feedbackLow;
    Smoother feedback, startSide, mix;
    float samplesPerMillisecond = 48.0f;
    float feedbackCoefficient = 0;
};
} // namespace cyfrin
