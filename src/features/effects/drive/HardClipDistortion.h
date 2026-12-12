#pragma once

#include "core/dsp/ButterworthFilter.h"

namespace cyfrin
{
class HardClipDistortion
{
public:
    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        OnePole inputCoupling, outputCoupling;
        float previous = 0.0f;
    };

    std::array<Channel, 2> channels {};
    ButterworthFilter<PassBand::low> filter;
    Smoother drive, asymmetry, level;
    float inputCoefficient = 0.0f;
    float outputCoefficient = 0.0f;
};
} // namespace cyfrin
