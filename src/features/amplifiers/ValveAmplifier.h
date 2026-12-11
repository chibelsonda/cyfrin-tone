#pragma once

#include "core/dsp/OversampledWaveshaper.h"

namespace cyfrin
{
class ValveAmplifier
{
public:
    void prepare(double sampleRate) noexcept;
    void reset() noexcept
    {
        channels = {};
        waveshaper.reset();
    }
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        OnePole low, high, tone, sag, depth;
    };
    OversampledWaveshaper waveshaper;
    std::array<Channel, 2> channels {};
    Smoother gain, bass, middle, treble, presence, sag, level, depth;
    float lowCoefficient = 0, highCoefficient = 0, sagCoefficient = 0, guitarCut = 0, depthCoefficient = 0;
};
} // namespace cyfrin
