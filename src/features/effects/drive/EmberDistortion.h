#pragma once

#include "core/dsp/OversampledWaveshaper.h"

namespace cyfrin
{
/**
 * @brief Asymmetric 4× oversampled distortion with partial bass bypass.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class EmberDistortion
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate) noexcept;
    /**
     * @brief Update drive, tone, and output level.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Clip the upper portion of the signal asymmetrically and blend back part of the bass.
     * @param samples One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo samples) noexcept;

private:
    OversampledWaveshaper waveshaper;
    std::array<OnePole, 2> low, toneFilter;
    Smoother gain, tone, level;
    double rate = 48000;
    float lowCoefficient = 0;
};
} // namespace cyfrin
