#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
class StereoWidth
{
public:
    void prepare(double sampleRate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    Smoother adjustment;
};
} // namespace cyfrin
