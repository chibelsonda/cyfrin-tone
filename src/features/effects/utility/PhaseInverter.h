#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
class PhaseInverter
{
public:
    void prepare(double sampleRate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    Stereo polarity { 1.0f, 1.0f };
    Stereo target { 1.0f, 1.0f };
    float step = 0.0f;
};
} // namespace cyfrin
