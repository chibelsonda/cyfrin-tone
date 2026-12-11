#pragma once

#include "features/effects/delay/CrossfadingStereoDelay.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
class BucketBrigadeDelay
{
public:
    void prepare(double sampleRate);
    void configure(const Values& values, double bpm, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    CrossfadingStereoDelay taps;
    std::array<OnePole, 2> inputLow, outputLow;
    StereoLfo clock;
    Smoother feedback, modulation, mix, bandwidth;
    double rate = 48000.0;
    float samplesPerMillisecond = 48.0f;
};
} // namespace cyfrin
