#pragma once

#include "core/dsp/StereoPeakEnvelope.h"
#include "core/dsp/WahResonator.h"

namespace cyfrin
{
class AutoWah
{
public:
    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;
    float position() const noexcept { return sweep.current * 100.0f; }

private:
    WahResonator resonator;
    std::array<double, 65> warpedCentres {};
    Smoother sensitivity, range, sweep;
    StereoPeakEnvelope envelope;
};
} // namespace cyfrin
