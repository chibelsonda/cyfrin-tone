#pragma once

#include "core/dsp/OversampledWaveshaper.h"
#include "core/dsp/StateVariableFilter.h"

namespace cyfrin
{
class AcousticPreamplifier
{
public:
    void prepare(double rate) noexcept;
    void reset() noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    struct Channel
    {
        OnePole coupling, bandwidth, bass, treble, presence, supply;
        StateVariableFilter<float> middle, notch;
    };

    OversampledWaveshaper oversampling;
    std::array<Channel, 2> channels {};
    Smoother gain, bass, middle, treble, presence, sag, master, notchFrequency, notch;
    StateVariableFilter<float>::Coefficients midBand {};
    double oversampledRate = 192000.0;
    float couplingCorner = 0, bandwidthCorner = 0, bassCorner = 0, trebleCorner = 0;
    float presenceCorner = 0, supplyCorner = 0;
};
} // namespace cyfrin
