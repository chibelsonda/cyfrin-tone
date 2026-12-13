#pragma once

#include "core/dsp/DelayLine.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
class AnalogChorus
{
public:
    void prepare(double sampleRate);
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    std::array<DelayLine, 2> lines;
    std::array<OnePole, 2> inputFilter, recoveryFilter;
    StereoLfo lfo;
    Smoother depth, tone, mix;
    double rate = 48000.0;
    float samplesPerMillisecond = 48.0f, inputCoefficient = 0.0f;
};
} // namespace cyfrin
