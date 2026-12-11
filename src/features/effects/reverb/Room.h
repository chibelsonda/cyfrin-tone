#pragma once

#include "features/effects/delay/CrossfadingStereoDelay.h"
#include "features/effects/reverb/DiffusedReverbTank.h"
#include "features/effects/reverb/ReverbOutput.h"

namespace cyfrin
{
class Room
{
public:
    void prepare(double sampleRate);
    void reset() noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input, float sendGain = 1.0f) noexcept;

private:
    Stereo earlyReflections(Stereo input, float size) noexcept;

    CrossfadingStereoDelay preDelay;
    std::array<DelayLine, 2> reflectionLines;
    DiffusedReverbTank tank;
    Smoother size;
    ReverbOutput output;
    float samplesPerMillisecond = 48.0f;
};
} // namespace cyfrin
