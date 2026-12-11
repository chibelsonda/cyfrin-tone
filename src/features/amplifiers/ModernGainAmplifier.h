#pragma once

#include "core/dsp/OversampledWaveshaper.h"

namespace cyfrin
{
class ModernGainAmplifier
{
public:
    void prepare(double rate) noexcept;
    void reset() noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    struct Channel
    {
        OnePole inputCoupling, tightShelf, interstageCoupling, interstageTone;
        OnePole bass, treble, supply, presence, resonanceUpper, resonanceLower;
    };
    OversampledWaveshaper oversampling;
    std::array<Channel, 2> channels {};
    Smoother firstGain, secondGain, bass, middle, treble, presence, sag, master, resonance, tight;
    float inputCoupling = 0, tightShelf = 0, interstageCoupling = 0, interstageTone = 0;
    float bassCorner = 0, trebleCorner = 0, supplyCorner = 0, presenceCorner = 0;
    float resonanceUpper = 0, resonanceLower = 0;
};
} // namespace cyfrin
