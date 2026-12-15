#pragma once

#include "core/dsp/GranularPitchShift.h"
#include "core/dsp/MonophonicPitchTracker.h"

namespace cyfrin
{
/**
 * @brief Diatonic harmony voice driven by a tracked input note.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class Harmonizer
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate);
    /**
     * @brief Update key, scale, interval, and wet mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Track the note, choose the corresponding scale degree, and mix the shifted voice.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;

private:
    /// Convert the tracker frequency in Hz to a note candidate used for diatonic lookup.
    void updateNote(float hertz) noexcept;
    /// Recompute the desired scale shift and set the shifter target when a valid harmony exists.
    void updateHarmony(bool immediate) noexcept;

    std::array<MonophonicPitchTracker, 2> trackers;
    GranularPitchShift voice;
    Smoother mix, lock;
    float previousPitch = 0.0f;
    int note = -1, key = 0, shift = 0;
    std::size_t scale = 0, interval = 0, trackingChannel = 0;
};
} // namespace cyfrin
