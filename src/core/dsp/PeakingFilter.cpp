#include "core/dsp/PeakingFilter.h"

#include <cmath>
#include <complex>
#include <numbers>

namespace cyfrin
{
PeakingFilter::Coefficients PeakingFilter::design(double rate, float frequency, float q, float gainDb) noexcept
{
    const auto omega = 2.0f * std::numbers::pi_v<float> * frequency / static_cast<float>(rate);
    const auto alpha = std::sin(omega) / (2 * q);
    const auto a = dbToGain(gainDb * 0.5f);
    const auto b1 = -2 * std::cos(omega);
    const auto denominator = 1 + alpha / a;
    return { (1 + alpha * a) / denominator, b1 / denominator,
             (1 - alpha * a) / denominator, b1 / denominator, (1 - alpha / a) / denominator };
}

double PeakingFilter::Coefficients::magnitudeDb(double rate, double frequency) const noexcept
{
    const auto delay = std::polar(1.0, -2.0 * std::numbers::pi * frequency / rate);
    const auto numerator = static_cast<double>(b0) + (static_cast<double>(b1) + static_cast<double>(b2) * delay) * delay;
    const auto denominator = 1.0 + (static_cast<double>(a1) + static_cast<double>(a2) * delay) * delay;
    return 20.0 * std::log10(std::abs(numerator / denominator));
}

void PeakingFilter::prepare(double rate) noexcept
{
    first = {};
    second = {};
    for (auto& coefficient : coefficients)
        setSpeed(coefficient, 14, rate);
}

void PeakingFilter::configure(Coefficients target, bool immediate) noexcept
{
    const std::array values { target.b0, target.b1, target.b2, target.a1, target.a2 };
    for (std::size_t i = 0; i < values.size(); ++i)
        update(coefficients[i], values[i], immediate);
}

Stereo PeakingFilter::process(Stereo samples) noexcept
{
    const auto b0 = coefficients[0].next();
    const auto b1 = coefficients[1].next();
    const auto b2 = coefficients[2].next();
    const auto a1 = coefficients[3].next();
    const auto a2 = coefficients[4].next();
    for (std::size_t channel = 0; channel < samples.size(); ++channel)
    {
        const auto output = b0 * samples[channel] + first[channel];
        first[channel] = keepNormal(b1 * samples[channel] - a1 * output + second[channel]);
        second[channel] = keepNormal(b2 * samples[channel] - a2 * output);
        samples[channel] = output;
    }
    return samples;
}
} // namespace cyfrin
