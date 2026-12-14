#pragma once

#include "core/dsp/StereoPeakEnvelope.h"
#include "features/effects/dynamics/GateDynamics.h"

namespace cyfrin
{
class AdaptiveGate
{
public:
    void prepare(double sampleRate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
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
