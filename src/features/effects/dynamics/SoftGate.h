#pragma once

#include "core/dsp/StereoPeakEnvelope.h"
#include "features/effects/dynamics/GateDynamics.h"

namespace cyfrin
{
/**
 * @brief Gate with a soft attenuation curve, hysteresis, and hold timing.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class SoftGate
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate) noexcept;
    /**
     * @brief Update threshold, knee, softness, hysteresis, timing, and attenuation range.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Apply initial settings immediately when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Track the detector and smooth the gain between closed and open levels.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;
    GateReadings readings() const noexcept;

private:
    StereoPeakEnvelope detector;
    GateHold hold;
    GateGain gain;
    Smoother threshold, ratio, knee, range, hysteresis;
    double rate = 48000.0;
    unsigned holdSamples = 0;
    float levelDb = -180.0f, attack = 0.0f, release = 0.0f;
};
} // namespace cyfrin
