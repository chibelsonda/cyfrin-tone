#pragma once

#include "core/dsp/DelayLine.h"
#include "core/dsp/DspPrimitives.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
/**
 * @brief Stereo chorus using interpolated delay taps with independent phase offsets.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class StereoChorus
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
     * @brief Read the left and right moving taps and combine them with dry audio.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;

private:
    std::array<DelayLine, 2> lines;
    std::array<OnePole, 2> wetLow, wetHigh;
    StereoLfo lfo;
    Smoother depth, mix;
    float samplesPerMillisecond = 48.0f, lowCoefficient = 0, highCoefficient = 0;
};
} // namespace cyfrin
