#pragma once

#include "core/dsp/DspPrimitives.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
class StereoTremolo
{
public:
    void prepare(double sampleRate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    StereoLfo lfo;
    Smoother depth, shape;
};
} // namespace cyfrin
