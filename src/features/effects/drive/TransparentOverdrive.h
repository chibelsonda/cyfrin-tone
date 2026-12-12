#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
class TransparentOverdrive
{
public:
    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        double previousInput = 0.0;
        double previousIntegral = 0.0;
        OnePole dc, low;
    };
    std::array<Channel, 2> channels {};
    Smoother drive, treble, blend, level;
    float dcCoefficient = 0.0f, lowCoefficient = 0.0f;
};
} // namespace cyfrin
