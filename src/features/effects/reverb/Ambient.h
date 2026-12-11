#pragma once

#include "features/effects/delay/CrossfadingStereoDelay.h"
#include "features/effects/reverb/DiffusedReverbTank.h"
#include "features/effects/reverb/ReverbOutput.h"

namespace cyfrin
{
class Ambient
{
public:
    void prepare(double sampleRate);
    void reset() noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input, float sendGain = 1.0f) noexcept;

private:
    Stereo spreadInput(Stereo input, float scale) noexcept;

    CrossfadingStereoDelay preDelay;
    std::array<DelayLine, 2> onsetLines;
    DiffusedReverbTank tank;
    Smoother size;
    ReverbOutput output;
    float samplesPerMillisecond = 48.0f;
};
} // namespace cyfrin
