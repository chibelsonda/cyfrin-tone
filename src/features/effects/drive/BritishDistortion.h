#pragma once

#include "core/dsp/CausalOversampler.h"

namespace cyfrin
{
class BritishDistortion
{
public:
    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        OnePole inputCoupling, preampBandwidth, interstage, tone, outputCoupling;
    };

    std::array<Channel, 2> channels {};
    CausalOversamplerAt<8> oversampler;
    Smoother preampGain, diodeGain, tight, tone, level;
    double internalRate = 192000.0;
    float bandwidthCoefficient = 0.0f;
    float interstageCoefficient = 0.0f;
    float outputCouplingCoefficient = 0.0f;
};
} // namespace cyfrin
