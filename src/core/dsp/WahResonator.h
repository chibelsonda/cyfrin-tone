#pragma once

#include "core/dsp/DspPrimitives.h"
#include "core/dsp/StateVariableFilter.h"

namespace cyfrin
{
struct WahResponse
{
    double centreHz, warpedCentre;
    static WahResponse design(double rate, float position) noexcept;
    double magnitudeDb(double rate, double frequency) const noexcept;
};

class WahResonator
{
public:
    void reset() noexcept { cells = {}; }
    Stereo process(Stereo input, double warpedCentre) noexcept;

private:
    std::array<StateVariableFilter<double>, 2> cells {};
};
} // namespace cyfrin
