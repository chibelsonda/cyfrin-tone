#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
class GuitarSustainer
{
public:
    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;
    float gainBoost() const noexcept { return boostDb; }

private:
    OnePole envelope, lift;
    Smoother sustain, bloom, floor, level;
    double sampleRate = 48000.0;
    float peakRelease = 0.0f, liftRelease = 0.0f;
    float boostDb = 0.0f;
};
} // namespace cyfrin
