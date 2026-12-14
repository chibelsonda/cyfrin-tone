#pragma once

#include "core/dsp/CausalOversampler.h"

namespace cyfrin
{
class SiliconFuzz
{
public:
    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        OnePole inputCoupling, baseCoupling, biasCharge, tone, outputCoupling;
    };

    std::array<Channel, 2> channels {};
    CausalOversamplerAt<8> oversampler;
    Smoother fuzz, bias, tone, level;
    double sampleRate = 48000.0;
    float inputCoefficient = 0.0f, baseCoefficient = 0.0f, outputCoefficient = 0.0f;
    float chargeAttack = 0.0f, chargeRelease = 0.0f;
};
} // namespace cyfrin
