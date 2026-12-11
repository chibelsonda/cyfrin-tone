#pragma once

#include "core/dsp/DspPrimitives.h"
#include "core/dsp/DelayLine.h"

namespace cyfrin
{
class Hall
{
public:
    void prepare(double rate);
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;
private:
    std::array<DelayLine, 8> lines;
    std::array<DelayLine, 4> diffusers;
    std::array<DelayLine, 2> predelay;
    std::array<OnePole, 8> damping, dc;
    std::array<float, 8> lengths {};
    std::array<float, 4> diffuserLengths {};
    std::array<Smoother, 8> decay;
    Smoother dampingCoefficient, mix;
    float lowCoefficient = 0;
    double rate = 48000;
};
} // namespace cyfrin
