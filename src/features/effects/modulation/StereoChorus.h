#pragma once

#include "core/dsp/DelayLine.h"
#include "core/dsp/DspPrimitives.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
class StereoChorus
{
public:
    void prepare(double sampleRate);
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    std::array<DelayLine, 2> lines;
    std::array<OnePole, 2> wetLow, wetHigh;
    StereoLfo lfo;
    Smoother depth, mix;
    float samplesPerMillisecond = 48.0f, lowCoefficient = 0, highCoefficient = 0;
};
} // namespace cyfrin
