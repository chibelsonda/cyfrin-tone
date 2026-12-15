#pragma once

#include "features/effects/delay/CrossfadingStereoDelay.h"

namespace cyfrin
{
/**
 * @brief Multi-tap echo with stereo spread and a separate regeneration path.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class MultiTapDelay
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
     * @brief Update tempo timing, spread, regeneration, and wet mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param bpm Positive finite tempo in beats per minute for synchronized timing.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, double bpm, bool immediate) noexcept;
    /**
     * @brief Read the related taps from a single delay transition and render the composite echo.
     * @param input One stereo frame in linear amplitude.
     * @param sendGain Normalized input send in [0, 1]. Zero lets the existing tail decay.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input, float sendGain = 1.0f) noexcept;

private:
    CrossfadingStereoDelay delay;
    std::array<OnePole, 2> feedbackLow;
    Smoother feedback, spread, mix;
    float samplesPerMillisecond = 48.0f;
    float feedbackCoefficient = 0;
};
} // namespace cyfrin
