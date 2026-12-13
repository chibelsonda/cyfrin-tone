#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
class StereoBalance
{
public:
    void prepare(double sampleRate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input, bool stereoOutput) noexcept;

private:
    float current = 0.0f, target = 0.0f;
    float step = 0.0f;
};
} // namespace cyfrin
