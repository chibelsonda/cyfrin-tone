#pragma once

#include "core/dsp/OversampledWaveshaper.h"

namespace cyfrin
{
class ClassicRockAmplifier
{
public:
    void prepare(double rate) noexcept;
    void reset() noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    struct Channel
    {
        OnePole coupling, leadShelf, interstage, driverTone, bass, treble, supply, feedback, presence;
    };

    OversampledWaveshaper oversampling;
    std::array<Channel, 2> channels {};
    Smoother gain, bass, middle, treble, presence, sag, master, damping, lead;
    float couplingCorner = 0, leadCorner = 0, interstageCorner = 0, driverCorner = 0;
    float bassCorner = 0, trebleCorner = 0, supplyCorner = 0, feedbackCorner = 0, presenceCorner = 0;
};
} // namespace cyfrin
