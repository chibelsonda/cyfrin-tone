#pragma once

#include "core/dsp/StereoPeakEnvelope.h"

namespace cyfrin
{
class Expander
{
public:
    void prepare(double sampleRate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;
    float gainReduction() const noexcept { return reduction.value; }

private:
    StereoPeakEnvelope detector;
    OnePole reduction;
    Smoother threshold, ratio, attack, release, range, knee;
    double rate = 48000.0;
};
} // namespace cyfrin
