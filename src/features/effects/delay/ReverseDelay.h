#pragma once

#include "core/dsp/ReverseWindow.h"

namespace cyfrin
{
/**
 * @brief Overlapping reverse audio windows with filtered regeneration.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class ReverseDelay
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
     * @brief Update tempo timing, regeneration, tone, and wet mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param bpm Positive finite tempo in beats per minute for synchronized timing.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, double bpm, bool immediate) noexcept;
    /**
     * @brief Read the reverse windows and feed their filtered return into subsequent windows.
     * @param input One stereo frame in linear amplitude.
     * @param sendGain Normalized input send in [0, 1]. Zero lets the existing tail decay.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input, float sendGain = 1.0f) noexcept;

private:
    ReverseWindow reverse;
    std::array<OnePole, 2> feedbackLow;
    Smoother feedback, tone, mix;
    double rate = 48000.0;
};
} // namespace cyfrin
