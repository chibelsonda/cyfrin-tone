#pragma once

#include "core/dsp/DelayLine.h"
#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
class OctaveUp
{
public:
    void prepare(double sampleRate);
    void reset() noexcept;
    Stereo process(Stereo input) noexcept;

private:
    std::array<DelayLine, 2> lines;
    std::array<std::array<OnePole, 3>, 2> filters;
    std::size_t halfWindow = 1, phase = 0;
    float coefficient = 0;
};
} // namespace cyfrin
