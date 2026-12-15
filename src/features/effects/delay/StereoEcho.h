#pragma once

#include "core/dsp/DspPrimitives.h"
#include "core/dsp/DelayLine.h"

namespace cyfrin
{
/**
 * @brief Stereo echo with tempo-aware tap changes and filtered regeneration.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class StereoEcho
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param rate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double rate);
    /// Discard accumulated processing history while retaining prepared storage.
    void reset() noexcept;
    /**
     * @brief Update tempo division or time in ms, regeneration, and wet mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param bpm Positive finite tempo in beats per minute for synchronized timing.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, double bpm, bool immediate) noexcept;
    /**
     * @brief Render the two echo channels with a crossfade during tap changes.
     * @param samples One stereo frame in linear amplitude.
     * @param sendGain Normalized input send in [0, 1]. Zero lets the existing tail decay.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo samples, float sendGain = 1.0f) noexcept;
private:
    std::array<DelayLine, 2> lines;
    std::array<OnePole, 2> feedbackLow, feedbackHigh;
    float lowCoefficient = 0, highCoefficient = 0;
    Smoother time, feedback, mix;
    double rate = 48000;
};
} // namespace cyfrin
