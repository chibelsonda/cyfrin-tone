#pragma once

#include <cmath>
#include <numbers>

namespace cyfrin
{
inline double prewarpFrequency(double rate, double frequency) noexcept
{
    return std::tan(std::numbers::pi * frequency / rate);
}

template<class Sample>
struct StateVariableFilter
{
    struct Coefficients
    {
        Sample g, k, h;
    };

    struct Output
    {
        Sample band, low;
    };

    static Coefficients design(Sample frequency, Sample damping) noexcept
    {
        return { frequency, damping, Sample { 1 } / (Sample { 1 } + frequency * (frequency + damping)) };
    }

    Output process(Sample input, Coefficients coefficients) noexcept
    {
        const auto band = coefficients.h * (first + coefficients.g * (input - second));
        const auto low = second + coefficients.g * band;
        first = keepNormal(Sample { 2 } * band - first);
        second = keepNormal(Sample { 2 } * low - second);
        return { band, low };
    }

private:
    static Sample keepNormal(Sample sample) noexcept
    {
        return std::abs(sample) < static_cast<Sample>(1.0e-20f) ? Sample {} : sample;
    }

    Sample first {}, second {};
};
} // namespace cyfrin
