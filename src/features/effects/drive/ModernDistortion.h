#pragma once

#include "core/dsp/CausalOversampler.h"
#include "core/dsp/PeakingStage.h"

namespace cyfrin
{
class ModernDistortion
{
public:
    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        StateVariableFilter<float> crossover;
        OnePole interstage, presenceLow, outputCoupling;
    };

    std::array<Channel, 2> channels {};
    CausalOversamplerAt<8> oversampler;
    PeakingStage contour;
    Smoother drive, crossover, bassLevel, presence, level;
    double internalRate = 192000.0;
    float interstageCoefficient = 0.0f;
    float presenceCoefficient = 0.0f;
    float outputCoefficient = 0.0f;
};
} // namespace cyfrin
