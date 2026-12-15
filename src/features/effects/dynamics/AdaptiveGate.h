#pragma once

#include "core/dsp/StereoPeakEnvelope.h"
#include "features/effects/dynamics/GateDynamics.h"

namespace cyfrin
{
/**
 * @brief Noise gate that can estimate a changing noise floor.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class AdaptiveGate
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate) noexcept;
    /**
     * @brief Update floor bounds, learning behavior, detector, hysteresis, attenuation range, and release.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Apply initial settings immediately when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Update the floor estimate and apply gain from the gate state.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;
    GateReadings readings() const noexcept;

private:
    StereoPeakEnvelope detector;
    NoiseFloor noise;
    OnePole rms, threshold;
    GateHold hold;
    GateGain gain;
    double rate = 48000.0;
    float lower = -78.0f, upper = -48.0f, manual = -63.0f, margin = 10.0f, hysteresis = 5.0f;
    float levelDb = -180.0f, reductionGain = 0.0f, sensitivityDb = 0.0f;
    float attack = 0.0f, release = 0.0f, learning = 0.0f, adaptation = 0.0f, estimation = 0.0f, transition = 0.0f;
    unsigned holdSamples = 0, mode = 1;
    bool freeze = false;
};
} // namespace cyfrin
