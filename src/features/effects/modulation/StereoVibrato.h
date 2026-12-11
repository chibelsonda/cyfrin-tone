#pragma once

#include "core/dsp/DelayLine.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
class StereoVibrato
{
public:
    void prepare(double sampleRate);
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    std::array<DelayLine, 2> lines;
    StereoLfo lfo;
    Smoother depth;
    float samplesPerMillisecond = 48.0f;
};
} // namespace cyfrin
