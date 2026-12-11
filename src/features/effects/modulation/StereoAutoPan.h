#pragma once

#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
class StereoAutoPan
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
