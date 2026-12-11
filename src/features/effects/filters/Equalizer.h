#pragma once

#include "core/dsp/PeakingFilter.h"

namespace cyfrin
{
class Equalizer
{
public:
    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;
private:
    PeakingFilter filter;
    double rate = 48000;
};
} // namespace cyfrin
