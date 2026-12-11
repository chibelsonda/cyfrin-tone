#pragma once

#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
class OpticalVibe
{
public:
    void prepare(double sampleRate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    struct Channel
    {
        OnePole lamp;
        std::array<AllPassLattice, 4> stages;
    };

    std::array<Channel, 2> channels;
    std::array<double, 4> centerPoles {};
    StereoLfo lfo;
    Smoother depth, mix;
    float lampRise = 0, lampFall = 0;
};
} // namespace cyfrin
