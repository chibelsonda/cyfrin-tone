#pragma once

#include "core/dsp/OversampledWaveshaper.h"
#include "core/dsp/StateVariableFilter.h"

namespace cyfrin
{
class HotRoddedLeadAmplifier
{
public:
    void prepare(double rate) noexcept;
    void reset() noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    struct Channel
    {
        OnePole coupling, interstage, cascadeCoupling, cascadeTone, bass, treble, supply, presence;
        StateVariableFilter<float> focusFilter;
    };

    OversampledWaveshaper oversampling;
    std::array<Channel, 2> channels {};
    Smoother drive, bass, middle, treble, presence, sag, master, focus, cascade;
    StateVariableFilter<float>::Coefficients focusCoefficients {};
    float couplingCorner = 0, interstageCorner = 0, cascadeCouplingCorner = 0, cascadeToneCorner = 0;
    float bassCorner = 0, trebleCorner = 0, supplyCorner = 0, presenceCorner = 0;
};
} // namespace cyfrin
