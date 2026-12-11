#pragma once

#include "core/dsp/OctaveUp.h"
#include "features/effects/delay/CrossfadingStereoDelay.h"

namespace cyfrin
{
class ShimmerDelay
{
public:
    void prepare(double sampleRate);
    void reset() noexcept;
    void configure(const Values& values, double bpm, bool immediate) noexcept;
    Stereo process(Stereo input, float sendGain = 1.0f) noexcept;

private:
    CrossfadingStereoDelay delay;
    OctaveUp pitch;
    std::array<OnePole, 2> feedbackLow;
    Smoother feedback, shimmer, mix;
    float samplesPerMillisecond = 48.0f;
    float feedbackCoefficient = 0;
};
} // namespace cyfrin
