#pragma once

#include "core/dsp/DspPrimitives.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
class FourStagePhaser
{
public:
    void prepare(double sampleRate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    struct Channel
    {
        std::array<AllPassLattice, 4> stages;
        float previousWet = 0;
    };

    std::array<Channel, 2> channels;
    StereoLfo lfo;
    Smoother depth, feedback, mix;
    double prewarpScale = 0;
};
} // namespace cyfrin
