#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
/**
 * @brief Stereo-linked feedback compressor with parallel blend.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class FetCompressor
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param rate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double rate) noexcept;
    /**
     * @brief Update threshold, ratio, attack, release, makeup, and blend.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Update gain from the feedback detector and mix the compressed output with the input.
     * @param samples One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo samples) noexcept;
    float gainReduction() const noexcept { return reductionDb; }

private:
    Smoother threshold, ratio, attack, release, mix, makeup;
    double sampleRate = 48000.0;
    float reductionDb = 0.0f, cellGain = 1.0f;
};
} // namespace cyfrin
