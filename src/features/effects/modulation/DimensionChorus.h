#pragma once

#include "core/dsp/DelayLine.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
class DimensionChorus
{
public:
    void prepare(double sampleRate);
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    std::array<DelayLine, 2> lines;
    std::array<OnePole, 2> wetLow, wetHigh;
    StereoLfo lfo;
    Smoother depth, width, mix;
    float samplesPerMillisecond = 48.0f;
    float lowCoefficient = 0.0f, highCoefficient = 0.0f;
};
} // namespace cyfrin
