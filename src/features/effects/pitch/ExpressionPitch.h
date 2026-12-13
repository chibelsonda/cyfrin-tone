#pragma once

#include "core/dsp/GranularPitchShift.h"

namespace cyfrin
{
class ExpressionPitch
{
public:
    void prepare(double sampleRate);
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    GranularPitchShift shifter;
    Smoother ratio, mix;
};
} // namespace cyfrin
