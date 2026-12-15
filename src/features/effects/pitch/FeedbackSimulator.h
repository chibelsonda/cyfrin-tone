#pragma once

#include "core/dsp/MonophonicPitchTracker.h"

namespace cyfrin
{
inline constexpr std::array feedbackHarmonics { "Fundamental", "Octave", "Octave + fifth" };

/**
 * @brief Tracks a note and adds a synthesized harmonic with a controlled rise.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class FeedbackSimulator
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate) noexcept;
    /// Clear note tracking and the state of the synthesized feedback voice.
    void reset() noexcept;
    /**
     * @brief Update harmonic selection, output level, and rise time.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Update the pitch estimate and blend a rising harmonic into the input.
     * @param input One stereo frame in linear amplitude.
     * @param enabled Normalized effect engagement in [0, 1].
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input, float enabled) noexcept;

private:
    struct Voice
    {
        MonophonicPitchTracker tracker;
        Smoother increment;
        double phase = 0.0;
        float pitch = 0.0f, reference = 0.0f, bloom = 0.0f;
        unsigned stableFrames = 0, quietFrames = 0;
    };

    std::array<Voice, 2> voices;
    Smoother level;
    double rate = 48000.0;
    float harmonic = 1.0f, riseStep = 0.0f, fallStep = 0.0f, referenceRetention = 0.0f;
    unsigned lockFrames = 0, muteFrames = 0;
};
} // namespace cyfrin
