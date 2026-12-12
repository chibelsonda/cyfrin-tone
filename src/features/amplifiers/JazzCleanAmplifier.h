#pragma once

#include "core/dsp/OversampledWaveshaper.h"
#include "core/dsp/StateVariableFilter.h"

namespace cyfrin
{
class JazzCleanAmplifier
{
public:
    void prepare(double rate) noexcept;
    void reset() noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    struct Channel
    {
        OnePole coupling, bandwidth, bass, treble, warmth, supply, presence;
        StateVariableFilter<float> middle;
    };

    OversampledWaveshaper oversampling;
    std::array<Channel, 2> channels {};
    Smoother gain, pad, bass, middle, treble, warmth, sag, presence, master;
    StateVariableFilter<float>::Coefficients midBand {};
    float couplingCorner = 0, bandwidthCorner = 0, bassCorner = 0, trebleCorner = 0;
    float warmthCorner = 0, supplyCorner = 0, presenceCorner = 0;
};
} // namespace cyfrin
