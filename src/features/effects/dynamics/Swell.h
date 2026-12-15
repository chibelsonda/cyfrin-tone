#pragma once

#include "core/dsp/StereoPeakEnvelope.h"

namespace cyfrin
{
/**
 * @brief Automatic note swell using fast and slow envelope followers.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class Swell
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate) noexcept;
    /// Clear onset detection and the current swell envelope.
    void reset() noexcept;
    /**
     * @brief Update detection threshold, swell attack, and wet mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Detect the note onset and ramp its audible level.
     * @param input One stereo frame in linear amplitude.
     * @param enabled Normalized effect engagement in [0, 1].
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input, float enabled) noexcept;

private:
    StereoPeakEnvelope fast, baseline;
    Smoother mix;
    double rate = 48000.0, phase = 0.0, attackStep = 0.0;
    float threshold = 0.0f, gain = 0.0f, fallStep = 0.0f;
    unsigned minimumRetriggerFrames = 0, framesUntilRetrigger = 0;
    unsigned rearmFrames = 0, quietFrames = 0;
    bool active = false, previousTransient = false;
};
} // namespace cyfrin
