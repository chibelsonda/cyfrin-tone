#pragma once

#include "core/dsp/OversampledWaveshaper.h"

namespace cyfrin
{
class EmberDistortion
{
public:
    void prepare(double sampleRate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;

private:
    OversampledWaveshaper waveshaper;
    std::array<OnePole, 2> low, toneFilter;
    Smoother gain, tone, level;
    double rate = 48000;
    float lowCoefficient = 0;
};
} // namespace cyfrin
