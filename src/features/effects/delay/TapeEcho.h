#pragma once

#include "features/effects/delay/CrossfadingStereoDelay.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
/**
 * @brief Tape-style echo with wow, flutter, and nonlinear repeat shaping.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class TapeEcho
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
     * @brief Update tempo timing, wow, flutter, drive, regeneration, and wet mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param bpm Positive finite tempo in beats per minute for synchronized timing.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, double bpm, bool immediate) noexcept;
    /**
     * @brief Modulate the repeat timing and shape the signal circulating through the feedback loop.
     * @param input One stereo frame in linear amplitude.
     * @param sendGain Normalized input send in [0, 1]. Zero lets the existing tail decay.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input, float sendGain = 1.0f) noexcept;

private:
    CrossfadingStereoDelay tape;
    std::array<OnePole, 2> playbackLow, outputLow;
    StereoLfo wowMotion, flutterMotion;
    Smoother feedback, wow, flutter, headroom, mix;
    float samplesPerMillisecond = 48.0f;
    float playbackCoefficient = 0, bassCoefficient = 0;
};
} // namespace cyfrin
