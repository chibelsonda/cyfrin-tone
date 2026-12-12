#pragma once

#include "core/dsp/OversampledWaveshaper.h"
#include "core/dsp/StateVariableFilter.h"

namespace cyfrin
{
class BassAmplifier
{
public:
    void prepare(double rate) noexcept;
    void reset() noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    struct Channel
    {
        OnePole coupling, driveInput, driveCoupling, driveTone, bass, treble, supply, presence;
        StateVariableFilter<float> middle, deep;
    };

    OversampledWaveshaper oversampling;
    std::array<Channel, 2> channels {};
    Smoother inputGain, driveGain, blend, bass, middle, treble, presence, sag, master, deep;
    StateVariableFilter<float>::Coefficients midBand {}, deepBand {};
    float couplingCorner = 0, driveInputCorner = 0, driveOutputCorner = 0, driveToneCorner = 0;
    float bassCorner = 0, trebleCorner = 0, presenceCorner = 0, supplyAttack = 0, supplyRelease = 0;
};
} // namespace cyfrin
