#include "core/dsp/DspPrimitives.h"

#include <cmath>
#include <numbers>

namespace cyfrin
{
float dbToGain(float decibels) noexcept { return std::exp(decibels * 0.11512925465f); }
float timeCoefficient(float milliseconds, double rate) noexcept
{
    // Use expm1 to keep precision when a long time constant makes the exponent small.
    return static_cast<float>(-std::expm1(-1000.0 / (milliseconds * rate)));
}
float lowpassCoefficient(float frequency, double rate) noexcept
{
    return static_cast<float>(-std::expm1(-2.0 * std::numbers::pi * frequency / rate));
}
float keepNormal(float sample) noexcept { return std::abs(sample) < 1.0e-20f ? 0.0f : sample; }

float Smoother::next() noexcept
{
    const auto difference = target - current;
    current = std::abs(difference) < 1.0e-7f ? target : current + coefficient * difference;
    return current;
}

float OnePole::process(float input, float coefficient) noexcept
{
    value = keepNormal(value + coefficient * (input - value));
    return value;
}
} // namespace cyfrin
