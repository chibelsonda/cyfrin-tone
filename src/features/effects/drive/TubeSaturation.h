#pragma once

#include "core/dsp/CausalOversampler.h"

namespace cyfrin
{
class TubeSaturation
{
public:
    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        OnePole inputCoupling, supplyLoad, tone, outputCoupling;
    };

    std::array<Channel, 2> channels {};
    CausalOversampler oversampler;
    Smoother drive, bias, sag, tone, level;
    double sampleRate = 48000.0;
    float inputCoefficient = 0.0f, outputCoefficient = 0.0f;
    float supplyAttack = 0.0f, supplyRecovery = 0.0f;
};
} // namespace cyfrin
