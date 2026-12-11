#pragma once

#include "core/dsp/DspPrimitives.h"
#include "core/dsp/Convolver.h"

#include <span>

namespace cyfrin
{
class Cabinet
{
public:
    void prepare(double rate, std::span<const float> impulse);
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;
private:
    std::array<Convolver, 2> convolvers;
    std::array<OnePole, 2> low, high;
    Smoother lowCoefficient, highCoefficient;
    double rate = 48000;
};
} // namespace cyfrin
