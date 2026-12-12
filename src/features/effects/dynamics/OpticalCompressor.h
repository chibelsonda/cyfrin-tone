#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
class OpticalCompressor
{
public:
    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;
    float gainReduction() const noexcept { return reductionDb; }

private:
    OnePole detector, fastCell, slowCell;
    Smoother threshold, attack, mix, makeup;
    double sampleRate = 48000.0;
    float detectorAttack = 0.0f, detectorRelease = 0.0f;
    float fastRelease = 0.0f, slowAttack = 0.0f, slowRelease = 0.0f;
    float reductionDb = 0.0f;
};
} // namespace cyfrin
