#pragma once

#include "core/dsp/OversampledWaveshaper.h"
#include "core/dsp/StateVariableFilter.h"

namespace cyfrin
{
class ProgressiveMetalAmplifier
{
public:
    void prepare(double rate) noexcept;
    void reset() noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    struct Channel
    {
        OnePole coupling, crossover, upperTone, interstage, bass, treble, supply, presence;
        StateVariableFilter<float> contourFilter;
    };

    OversampledWaveshaper oversampling;
    std::array<Channel, 2> channels {};
    Smoother lowDrive, upperDrive, bass, middle, treble, presence, sag, master, contour;
    StateVariableFilter<float>::Coefficients contourCoefficients {};
    float couplingCorner = 0, crossoverCorner = 0, upperToneCorner = 0, interstageCorner = 0;
    float bassCorner = 0, trebleCorner = 0, supplyCorner = 0, presenceCorner = 0;
};
} // namespace cyfrin
