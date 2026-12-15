#pragma once

#include "core/dsp/MonophonicPitchTracker.h"

namespace cyfrin
{
inline constexpr std::array guitarSynthWaveforms { "Sine", "Saw", "Pulse" };

/**
 * @brief Tracks guitar pitch to drive a synthesized voice.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class GuitarSynth
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate) noexcept;
    /// Reset note tracking and the synthesized voice for a fresh input stream.
    void reset() noexcept;
    /**
     * @brief Update oscillator waveform, attack, cutoff, and wet mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Update the tracked note and render a filtered oscillator voice beneath the input.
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
        std::array<OnePole, 2> lowpass;
        float phase = 0.0f, candidate = 0.0f, envelope = 0.0f;
        unsigned stableFrames = 0, quietFrames = 0;
    };

    std::array<Voice, 2> voices;
    Smoother sawWeight, pulseWeight, cutoff, mix;
    double rate = 48000.0;
    float attack = 0.0f, release = 0.0f, attackMs = 0.0f;
    unsigned lockFrames = 0, muteFrames = 0;
};
} // namespace cyfrin
