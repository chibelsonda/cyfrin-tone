#pragma once

#include "core/dsp/DelayLine.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
/**
 * @brief Chorus with a moving delay tap and tone-shaped wet signal.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class AnalogChorus
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate);
    /**
     * @brief Update LFO rate in Hz, sweep depth, tone, and wet mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Interpolate the modulated tap and blend the voiced delay with the dry signal.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;

private:
    std::array<DelayLine, 2> lines;
    std::array<OnePole, 2> inputFilter, recoveryFilter;
    StereoLfo lfo;
    Smoother depth, tone, mix;
    double rate = 48000.0;
    float samplesPerMillisecond = 48.0f, inputCoefficient = 0.0f;
};
} // namespace cyfrin
