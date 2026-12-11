#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
class Compressor
{
public:
    void prepare(double sampleRate) noexcept;
    void configure(const Values& values) noexcept;
    Stereo process(Stereo samples) noexcept;

private:
    double rate = 48000;
    float compressorEnvelope = 0, compressorAttack = 0, compressorRelease = 0;
    float thresholdDb = 0, ratio = 1, makeup = 1;
    Smoother compressorGain;
};
} // namespace cyfrin
