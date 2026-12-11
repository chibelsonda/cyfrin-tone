#pragma once

#include "core/dsp/OversampledWaveshaper.h"

namespace cyfrin
{
class TweedAmplifier
{
public:
    void prepare(double rate) noexcept;
    void reset() noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    struct Channel { OnePole coupling, bass, treble, supply, presence; };
    OversampledWaveshaper oversampling;
    std::array<Channel, 2> channels {};
    Smoother gain, bass, middle, treble, presence, sag, master, bias;
    float couplingCoefficient = 0, bassCoefficient = 0, trebleCoefficient = 0;
    float supplyCoefficient = 0, presenceCoefficient = 0;
};
} // namespace cyfrin
