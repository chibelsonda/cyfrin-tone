#pragma once

#include "features/effects/delay/CrossfadingStereoDelay.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
class DigitalDelay
{
public:
    void prepare(double sampleRate);
    void reset() noexcept;
    void configure(const Values& values, double bpm, bool immediate) noexcept;
    Stereo process(Stereo input, float sendGain = 1.0f) noexcept;

private:
    CrossfadingStereoDelay delay;
    StereoLfo motion;
    std::array<OnePole, 2> feedbackFilters;
    Smoother feedback, damping, depth, mix;
    double rate = 48000.0;
    float samplesPerMillisecond = 48.0f;
};
} // namespace cyfrin
