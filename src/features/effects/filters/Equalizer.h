#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
class Equalizer
{
public:
    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;
private:
    std::array<Smoother, 5> coefficients;
    Stereo first {}, second {};
    double rate = 48000;
};
} // namespace cyfrin
