#pragma once

#include "features/effects/delay/CrossfadingStereoDelay.h"

namespace cyfrin
{
class DuckingDelay
{
public:
    void prepare(double sampleRate);
    void reset() noexcept;
    void configure(const Values& values, double bpm, bool immediate) noexcept;
    Stereo process(Stereo input, float sendGain = 1.0f) noexcept;

private:
    CrossfadingStereoDelay delay;
    std::array<OnePole, 2> feedbackLow;
    OnePole envelope;
    Smoother feedback, duck, mix;
    double rate = 48000.0;
    float samplesPerMillisecond = 48.0f;
    float attack = 0, release = 0, feedbackCoefficient = 0;
};
} // namespace cyfrin
