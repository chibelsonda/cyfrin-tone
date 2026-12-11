#pragma once

#include "core/dsp/WahResonator.h"

namespace cyfrin
{
class Wah
{
public:
    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    WahResonator resonator;
    Smoother frequency;
    double rate = 48000.0;
    float previousPosition = 0.0f;
};
} // namespace cyfrin
