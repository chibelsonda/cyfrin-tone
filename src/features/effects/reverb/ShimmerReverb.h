#pragma once

#include "core/dsp/OctaveUp.h"
#include "features/effects/delay/CrossfadingStereoDelay.h"
#include "features/effects/reverb/DiffusedReverbTank.h"
#include "features/effects/reverb/ReverbOutput.h"

namespace cyfrin
{
class ShimmerReverb
{
public:
    void prepare(double sampleRate);
    void reset() noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input, float sendGain = 1.0f) noexcept;

private:
    CrossfadingStereoDelay preDelay;
    OctaveUp pitch;
    std::array<DelayLine, 2> octaveReturns;
    Stereo octaveReturnTaps {};
    DiffusedReverbTank tank;
    Smoother size, shimmer;
    ReverbOutput output;
    float samplesPerMillisecond = 48.0f;
};
} // namespace cyfrin
