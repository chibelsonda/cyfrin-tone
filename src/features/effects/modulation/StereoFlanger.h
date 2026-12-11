#pragma once

#include "core/dsp/DelayLine.h"
#include "core/dsp/DspPrimitives.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
class StereoFlanger
{
public:
    void prepare(double sampleRate);
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    std::array<DelayLine, 2> lines;
    std::array<OnePole, 2> feedbackFilter, lowCut;
    StereoLfo lfo;
    Smoother depth, feedback, mix;
    float samplesPerMillisecond = 48.0f, feedbackCoefficient = 0, lowCutCoefficient = 0;
};
} // namespace cyfrin
