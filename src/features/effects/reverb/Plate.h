#pragma once

#include "features/effects/delay/CrossfadingStereoDelay.h"
#include "features/effects/modulation/StereoLfo.h"
#include "features/effects/reverb/ReverbOutput.h"

namespace cyfrin
{
class Plate
{
public:
    void prepare(double sampleRate);
    void reset() noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input, float sendGain = 1.0f) noexcept;

private:
    struct Tank
    {
        std::array<DelayLine, 2> diffusers;
        DelayLine modulated, late;
        OnePole damping, dc;
        Smoother decay;
    };

    CrossfadingStereoDelay preDelay;
    std::array<std::array<DelayLine, 4>, 2> inputDiffusers;
    std::array<Tank, 2> tanks;
    StereoLfo motion;
    Smoother size, diffusion, modulation, dampingCoefficient;
    ReverbOutput output;
    double rate = 48000.0;
    float samplesPerMillisecond = 48.0f, dcCoefficient = 0.0f;
};
} // namespace cyfrin
