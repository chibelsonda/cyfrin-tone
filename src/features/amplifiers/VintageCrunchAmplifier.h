#pragma once

#include "core/dsp/OversampledWaveshaper.h"

namespace cyfrin
{
class VintageCrunchAmplifier
{
public:
    void prepare(double rate) noexcept;
    void reset() noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    struct Channel
    {
        OnePole normalCoupling, normalTone, brightCoupling, brightTone, interstage;
        OnePole bass, treble, supply, presence;
    };

    OversampledWaveshaper oversampling;
    std::array<Channel, 2> channels {};
    Smoother gain, bass, middle, treble, presence, sag, master, channelMix, boost;
    float normalCoupling = 0, normalTone = 0, brightCoupling = 0, brightTone = 0, interstage = 0;
    float bassCorner = 0, trebleCorner = 0, supplyCorner = 0, presenceCorner = 0;
};
} // namespace cyfrin
