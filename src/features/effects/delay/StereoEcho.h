#pragma once

#include "core/dsp/DspPrimitives.h"
#include "core/dsp/DelayLine.h"

namespace cyfrin
{
class StereoEcho
{
public:
    void prepare(double rate);
    void reset() noexcept;
    void configure(const Values& values, double bpm, bool immediate) noexcept;
    Stereo process(Stereo samples, float sendGain = 1.0f) noexcept;
private:
    std::array<DelayLine, 2> lines;
    std::array<OnePole, 2> feedbackLow, feedbackHigh;
    float lowCoefficient = 0, highCoefficient = 0;
    Smoother time, feedback, mix;
    double rate = 48000;
};
} // namespace cyfrin
