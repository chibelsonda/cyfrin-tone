#include "core/dsp/WahResonator.h"

#include <cmath>
#include <limits>

namespace cyfrin
{
namespace
{
constexpr double heelHz = 350.0;
constexpr double toeHz = 2200.0;
constexpr double damping = 1.0 / 3.3;
constexpr double peakGain = 1.25;
}

WahResponse WahResponse::design(double rate, float position) noexcept
{
    const auto centre = heelHz * std::pow(toeHz / heelHz, position * 0.01);
    return { centre, prewarpFrequency(rate, centre) };
}

double WahResponse::magnitudeDb(double rate, double frequency) const noexcept
{
    if (frequency <= 0.0 || frequency >= rate * 0.5)
        return -std::numeric_limits<double>::infinity();
    const auto ratio = prewarpFrequency(rate, frequency) / warpedCentre;
    const auto band = damping * ratio;
    return 20.0 * std::log10(peakGain * band / std::hypot(1.0 - ratio * ratio, band));
}

Stereo WahResonator::process(Stereo input, double warpedCentre) noexcept
{
    const auto coefficients = StateVariableFilter<double>::design(warpedCentre, damping);
    for (std::size_t channel = 0; channel < input.size(); ++channel)
        input[channel] = static_cast<float>(peakGain * damping * cells[channel].process(input[channel], coefficients).band);
    return input;
}
} // namespace cyfrin
