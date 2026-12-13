#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
class Limiter
{
public:
    void prepare(double sampleRate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    void reset() noexcept { gain = 1.0f; }
    Stereo process(Stereo input) noexcept;
    float gainReduction() const noexcept;

private:
    Smoother drive, ceiling, release;
    double rate = 48000.0;
    float gain = 1.0f;
};
} // namespace cyfrin
