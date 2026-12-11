#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
class PeakingFilter
{
public:
    struct Coefficients
    {
        float b0, b1, b2, a1, a2;
        double magnitudeDb(double rate, double frequency) const noexcept;
    };

    static Coefficients design(double rate, float frequency, float q, float gainDb) noexcept;
    void prepare(double rate) noexcept;
    void configure(Coefficients target, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;

private:
    std::array<Smoother, 5> coefficients;
    Stereo first {}, second {};
};
} // namespace cyfrin
