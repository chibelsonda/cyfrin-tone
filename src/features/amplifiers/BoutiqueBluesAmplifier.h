#pragma once

#include "core/dsp/OversampledWaveshaper.h"

namespace cyfrin
{
class BoutiqueBluesAmplifier
{
public:
    void prepare(double rate) noexcept;
    void reset() noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    struct Channel
    {
        OnePole coupling, fatLow, fatHigh, biasCharge, interstage, bass, treble, supply, presence;
    };

    OversampledWaveshaper oversampling;
    std::array<Channel, 2> channels {};
    Smoother gain, bass, middle, treble, presence, sag, master, bloom, fat;
    float couplingCorner = 0, fatLowCorner = 0, fatHighCorner = 0, interstageCorner = 0;
    float bassCorner = 0, trebleCorner = 0, supplyCorner = 0, presenceCorner = 0;
    float biasAttack = 0, biasRelease = 0;
};
} // namespace cyfrin
