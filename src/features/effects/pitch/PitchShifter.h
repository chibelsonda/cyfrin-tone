#pragma once

#include "core/dsp/GranularPitchShift.h"

namespace cyfrin
{
class PitchShifter
{
public:
    void prepare(double sampleRate);
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    GranularPitchShift shifter;
    Smoother mix;
};
} // namespace cyfrin
