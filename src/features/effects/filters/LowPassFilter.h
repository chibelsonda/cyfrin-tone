#pragma once

#include "core/dsp/ButterworthFilter.h"

namespace cyfrin
{
class LowPassFilter
{
public:
    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept { return filter.process(input); }

private:
    ButterworthFilter<PassBand::low> filter;
};
} // namespace cyfrin
