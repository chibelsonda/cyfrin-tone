#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
/**
 * @brief Stereo-linked compressor with attack and release smoothing.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class Compressor
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate) noexcept;
    /**
     * @brief Update threshold, ratio, attack, release, and makeup gain.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     */
    void configure(const Values& values) noexcept;
    /**
     * @brief Use the larger channel magnitude to determine a common stereo gain.
     * @param samples One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo samples) noexcept;

private:
    double rate = 48000;
    float compressorEnvelope = 0, compressorAttack = 0, compressorRelease = 0;
    float thresholdDb = 0, ratio = 1, makeup = 1;
    Smoother compressorGain;
};
} // namespace cyfrin
