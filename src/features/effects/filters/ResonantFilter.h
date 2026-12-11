#pragma once

#include "core/dsp/ResonantStage.h"

namespace cyfrin
{
class ResonantFilter
{
public:
    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    ResonantStage stage;
    Smoother frequency, damping, low, band, high, mix;
    double rate = 48000.0;
    float previousFrequency = 0.0f;
};
} // namespace cyfrin
