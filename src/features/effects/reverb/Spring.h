#pragma once

#include "features/effects/delay/CrossfadingStereoDelay.h"
#include "features/effects/modulation/StereoLfo.h"
#include "features/effects/reverb/ReverbOutput.h"

namespace cyfrin
{
class Spring
{
public:
    void prepare(double sampleRate);
    void reset() noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input, float sendGain = 1.0f) noexcept;

private:
    struct Dispersion
    {
        void prepare(double frequency, double bandwidth, double sampleRate) noexcept;
        void reset() noexcept { memory = {}; }
        float process(float input) noexcept;

        float a1 = 0.0f, a2 = 0.0f;
        Stereo memory {};
    };

    struct Tank
    {
        DelayLine line;
        std::array<Dispersion, 8> dispersion;
        OnePole damping, dc;
        Smoother decay;
    };

    CrossfadingStereoDelay preDelay;
    std::array<Tank, 2> tanks;
    StereoLfo motion;
    Smoother size, diffusion, modulation, dampingCoefficient;
    ReverbOutput output;
    double rate = 48000.0;
    float samplesPerMillisecond = 48.0f, dcCoefficient = 0.0f;
};
} // namespace cyfrin
