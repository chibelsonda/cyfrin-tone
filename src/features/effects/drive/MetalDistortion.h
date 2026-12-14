#pragma once

#include "core/dsp/CausalOversampler.h"
#include "core/dsp/PeakingFilter.h"

namespace cyfrin
{
class MetalDistortion
{
public:
    void prepare(double sampleRate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        StateVariableFilter<float> inputFilter;
        OnePole emphasis, interstage, edge, outputCoupling;
        float outputStage = 0.0f;
    };

    std::array<Channel, 2> channels {};
    CausalOversamplerAt<8> oversampler;
    PeakingFilter scoop;
    Smoother drive, tight, edge, level;
    double rate = 48000.0;
    float emphasisCoefficient = 0.0f, interstageCoefficient = 0.0f;
    float outputCoefficient = 0.0f, slewStep = 0.0f;
};
} // namespace cyfrin
