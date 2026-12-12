#pragma once

#include "core/dsp/DspPrimitives.h"
#include "core/dsp/StateVariableFilter.h"

namespace cyfrin
{
class MidBoostOverdrive
{
public:
    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        StateVariableFilter<float> midBand;
        OnePole dc;
        double lastInput = 0.0;
        double lastIntegral = 0.0;
    };

    std::array<Channel, 2> channels {};
    Smoother drive, focus, mids, level;
    double sampleRate = 48000.0;
    float dcCoefficient = 0.0f;
};
} // namespace cyfrin
