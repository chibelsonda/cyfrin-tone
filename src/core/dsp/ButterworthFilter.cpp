#include "core/dsp/ButterworthFilter.h"

#include <cmath>
#include <limits>

namespace cyfrin
{
ButterworthResponse ButterworthResponse::design(double rate, float cutoff, bool steep, PassBand pass) noexcept
{
    return { prewarpFrequency(rate, cutoff), steep, pass };
}

double ButterworthResponse::magnitudeDb(double warpedFrequency) const noexcept
{
    if (pass == PassBand::high && warpedFrequency <= 0.0)
        return -std::numeric_limits<double>::infinity();
    const auto ratio = pass == PassBand::high ? warpedCutoff / warpedFrequency : warpedFrequency / warpedCutoff;
    const auto square = ratio * ratio;
    const auto fourth = square * square;
    return -10.0 * std::log10(1.0 + (steep ? fourth * fourth : fourth));
}

template<PassBand Pass>
double ButterworthFilter<Pass>::Section::process(std::size_t channel, double input, Cell::Coefficients coefficients) noexcept
{
    const auto result = cells[channel].process(input, coefficients);
    if constexpr (Pass == PassBand::low)
        return result.low;
    else
        return input - coefficients.k * result.band - result.low;
}

template<PassBand Pass>
void ButterworthFilter<Pass>::prepare(double sampleRate, float initialCutoff, bool initialSteep) noexcept
{
    rate = sampleRate;
    gentle = steepFirst = steepSecond = {};
    setSpeed(cutoff, 18.0f, rate);
    setSpeed(slope, 15.0f, rate);
    configure(initialCutoff, initialSteep, true);
}

template<PassBand Pass>
void ButterworthFilter<Pass>::configure(float frequency, bool steep, bool immediate) noexcept
{
    if (immediate || frequency != previousCutoff)
    {
        previousCutoff = frequency;
        update(cutoff, static_cast<float>(prewarpFrequency(rate, frequency)), immediate);
    }
    update(slope, steep ? 1.0f : 0.0f, immediate);
}

template<PassBand Pass>
Stereo ButterworthFilter<Pass>::process(Stereo input) noexcept
{
    const auto g = static_cast<double>(cutoff.next());
    // Butterworth damping for a two-pole filter and the two sections of a four-pole filter.
    const auto gentleCoefficients = Cell::design(g, 1.4142135623730951);
    const auto steepFirstCoefficients = Cell::design(g, 1.8477590650225735);
    const auto steepSecondCoefficients = Cell::design(g, 0.7653668647301795);
    const auto blend = static_cast<double>(slope.next());
    for (std::size_t channel = 0; channel < input.size(); ++channel)
    {
        const auto shallow = gentle.process(channel, input[channel], gentleCoefficients);
        const auto first = steepFirst.process(channel, input[channel], steepFirstCoefficients);
        const auto deep = steepSecond.process(channel, first, steepSecondCoefficients);
        input[channel] = static_cast<float>(std::lerp(shallow, deep, blend));
    }
    return input;
}

template class ButterworthFilter<PassBand::low>;
template class ButterworthFilter<PassBand::high>;
} // namespace cyfrin
