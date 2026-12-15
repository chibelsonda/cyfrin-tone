#pragma once

#include "core/dsp/MonophonicPitchTracker.h"

namespace cyfrin
{
/**
 * @brief Monophonic octave voice generator with octave-up and sub-octave levels.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class Octaver
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate) noexcept;
    /**
     * @brief Update dry, upper octave, sub-octave, and tone.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Use the tracked pitch to synthesize octave voices and combine them with dry audio.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;

private:
    struct Channel
    {
        MonophonicPitchTracker tracker;
        Smoother increment, lock;
        double phase = 0;
    };

    std::array<Channel, 2> channels;
    Smoother dry, octave, sub, tone;
    double rate = 48000.0;
};
} // namespace cyfrin
