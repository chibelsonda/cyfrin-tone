#pragma once

#include "core/dsp/OversampledWaveshaper.h"

namespace cyfrin
{
class BoutiqueMelodicLeadAmplifier
{
public:
    void prepare(double rate) noexcept;
    void reset() noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    struct Channel
    {
        OnePole coupling, envelope, interstage, silk, bass, treble, supply, presence;
    };

    OversampledWaveshaper oversampling;
    std::array<Channel, 2> channels {};
    Smoother gain, bass, middle, treble, presence, sag, master, sustain, silk;
    float couplingCorner = 0, interstageCorner = 0, silkCorner = 0;
    float bassCorner = 0, trebleCorner = 0, supplyCorner = 0, presenceCorner = 0;
    float envelopeAttack = 0, envelopeRelease = 0;
};
} // namespace cyfrin
