#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
/**
 * @brief Simple stereo gate driven by a linked input envelope.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class NoiseGate
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate) noexcept;
    /**
     * @brief Update threshold and release time.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     */
    void configure(const Values& values) noexcept;
    /**
     * @brief Update the detector and apply the common gate gain.
     * @param samples One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo samples) noexcept;

private:
    double rate = 48000;
    float gateEnvelope = 0, gateGain = 0, gateAttack = 0, gateRelease = 0, gateThreshold = 0;
};
} // namespace cyfrin
