#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
class FetCompressor
{
public:
    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;
    float gainReduction() const noexcept { return reductionDb; }

private:
    Smoother threshold, ratio, attack, release, mix, makeup;
    double sampleRate = 48000.0;
    float reductionDb = 0.0f, cellGain = 1.0f;
};
} // namespace cyfrin
