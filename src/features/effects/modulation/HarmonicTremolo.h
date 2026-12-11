#pragma once

#include "core/dsp/DspPrimitives.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
class HarmonicTremolo
{
public:
    void prepare(double sampleRate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    StereoLfo lfo;
    Smoother depth, crossover;
    Stereo integrators {};
    double prewarpScale = 0;
};
} // namespace cyfrin
