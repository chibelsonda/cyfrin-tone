#pragma once

#include "core/dsp/StereoPeakEnvelope.h"
#include "features/effects/dynamics/GateDynamics.h"

namespace cyfrin
{
class SoftGate
{
public:
    void prepare(double sampleRate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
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
