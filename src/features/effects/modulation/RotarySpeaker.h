#pragma once

#include "core/dsp/DelayLine.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
/**
 * @brief Stereo rotary simulation with separate horn and drum modulation.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class RotarySpeaker
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate);
    /**
     * @brief Update rate in Hz, depth, stereo width, and wet mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Apply the horn and drum modulation to their bands before summing the rotary return.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;

private:
    struct Rotor
    {
        void prepare(double sampleRate, float excursionMilliseconds, float accelerationMilliseconds);
        Stereo process(Stereo band, float depth) noexcept;

        StereoLfo lfo;
        std::array<DelayLine, 2> lines;
        float center = 0, excursion = 0;
    };

    Rotor horn, drum;
    std::array<OnePole, 2> crossover;
    Smoother depth, mix;
    float crossoverCoefficient = 0;
};
} // namespace cyfrin
