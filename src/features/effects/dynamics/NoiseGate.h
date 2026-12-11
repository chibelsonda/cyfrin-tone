#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
class NoiseGate
{
public:
    void prepare(double sampleRate) noexcept;
    void configure(const Values& values) noexcept;
    Stereo process(Stereo samples) noexcept;

private:
    double rate = 48000;
    float gateEnvelope = 0, gateGain = 0, gateAttack = 0, gateRelease = 0, gateThreshold = 0;
};
} // namespace cyfrin
