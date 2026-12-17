#pragma once

#include "features/effects/delay/CrossfadingStereoDelay.h"

namespace cyfrin
{
/**
 * @brief Alternating stereo echo with a switchable starting side and optional paired repeats.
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
    /// Discard stored repeats and clear the input and feedback filters.
    void reset() noexcept;
    /**
     * @brief Update tempo timing, regeneration, starting side, pair mode, and wet mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param bpm Positive finite tempo in beats per minute for synchronized timing.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, double bpm, bool immediate) noexcept;
    /**
     * @brief Fold the send to mono and mix the stereo echoes with the dry frame.
     * In paired mode, play taps at one and two intervals on opposite sides, then regenerate the pair.
     * @param input One stereo frame in linear amplitude.
     * @param sendGain Normalized input send in [0, 1]. Zero lets the existing tail decay.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input, float sendGain = 1.0f) noexcept;

private:
    CrossfadingStereoDelay delay;
    std::array<OnePole, 2> feedbackLow;
    OnePole pairedSendLow;
    Smoother feedback, startSide, pairAmount, mix;
    float samplesPerMillisecond = 48.0f;
    float feedbackCoefficient = 0, pairedSendCoefficient = 0;
};
} // namespace cyfrin
