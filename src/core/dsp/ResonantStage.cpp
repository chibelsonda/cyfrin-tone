#include "core/dsp/ResonantStage.h"

namespace cyfrin
{
ResonantResponse ResonantResponse::design(double rate, float frequency, float resonance, ResonantMode mode,
                                         float mixPercent) noexcept
{
    const auto wet = tapsFor(mode);
    const auto mix = static_cast<double>(mixPercent) / 100.0;
    // Relative to the filter denominator, unity dry gain contributes all three taps.
    return { prewarpFrequency(rate, frequency), 1.0 / resonance,
             { std::lerp(1.0, wet.low, mix), std::lerp(1.0, wet.band, mix), std::lerp(1.0, wet.high, mix) } };
}

std::complex<double> ResonantResponse::transfer(double warpedInput) const noexcept
{
    const auto ratio = warpedInput / warpedFrequency;
    const auto square = ratio * ratio;
    const auto band = damping * ratio;
    return std::complex<double> { taps.low - taps.high * square, taps.band * band }
           / std::complex<double> { 1.0 - square, band };
}

double ResonantResponse::magnitudeDb(double rate, double frequency) const noexcept
{
    return 20.0 * std::log10(std::abs(transfer(prewarpFrequency(rate, frequency))));
}

Stereo ResonantStage::process(Stereo input, double warpedFrequency, double damping, ResonantTaps taps) noexcept
{
    const auto coefficients = StateVariableFilter<double>::design(warpedFrequency, damping);
    for (std::size_t channel = 0; channel < input.size(); ++channel)
    {
        const auto filtered = cells[channel].process(input[channel], coefficients);
        const auto band = coefficients.k * filtered.band;
        const auto high = input[channel] - band - filtered.low;
        input[channel] = static_cast<float>(taps.low * filtered.low + taps.band * band + taps.high * high);
    }
    return input;
}
} // namespace cyfrin
