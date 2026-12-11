#pragma once

#include "features/effects/delay/CrossfadingStereoDelay.h"

namespace cyfrin
{
class PingPongDelay
{
public:
    void prepare(double sampleRate);
    void configure(const Values& values, double bpm, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    CrossfadingStereoDelay delay;
    std::array<OnePole, 2> feedbackLow;
    Smoother feedback, startSide, mix;
    float samplesPerMillisecond = 48.0f;
    float feedbackCoefficient = 0;
};
} // namespace cyfrin
