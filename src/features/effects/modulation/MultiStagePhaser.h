#pragma once

#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
class MultiStagePhaser
{
public:
    static constexpr std::array<std::size_t, 3> stageCounts { 6, 8, 12 };

    void prepare(double sampleRate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    struct Channel
    {
        std::array<AllPassLattice, stageCounts.back()> stages;
        float previousWet = 0.0f;
    };

    std::array<Channel, 2> channels;
    StereoLfo lfo;
    Smoother depth, feedback, mix;
    std::array<Smoother, stageCounts.size()> tapWeights;
    double prewarpScale = 0.0;
};
} // namespace cyfrin
