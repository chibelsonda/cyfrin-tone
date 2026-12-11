#include "features/effects/filters/Equalizer.h"

#include <cmath>
#include <numbers>

namespace cyfrin
{
void Equalizer::prepare(double sampleRate) noexcept
{
    rate = sampleRate;
    first = {};
    second = {};
    for (auto& coefficient : coefficients)
        setSpeed(coefficient, 14, rate);
}
void Equalizer::configure(const Values& values, bool immediate) noexcept
{
    const auto omega = 2.0f * std::numbers::pi_v<float> * param(values, Param::eqFrequency) / static_cast<float>(rate);
    const auto alpha = std::sin(omega) / (2 * param(values, Param::eqQ));
    const auto a = dbToGain(param(values, Param::eqGain) * 0.5f);
    const auto b1 = -2 * std::cos(omega);
    const auto denominator = 1 + alpha / a;
    const std::array target { (1 + alpha * a) / denominator, b1 / denominator,
        (1 - alpha * a) / denominator, b1 / denominator, (1 - alpha / a) / denominator };
    for (std::size_t i = 0; i < target.size(); ++i)
        update(coefficients[i], target[i], immediate);
}
Stereo Equalizer::process(Stereo samples) noexcept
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
