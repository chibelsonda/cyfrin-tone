#include "core/dsp/PeakingStage.h"

#include <cmath>
namespace cyfrin
{
PeakingStage::Response PeakingStage::response(double rate, float frequency, float q, float gain) noexcept
{
    if (!supports(rate, frequency))
        return {};
    const auto a = static_cast<double>(dbToGain(gain * 0.5f));
    return { prewarpFrequency(rate, frequency), a / q, 1.0 / (q * a) };
}

std::complex<double> PeakingStage::Response::transfer(double warpedFrequency) const noexcept
{
    if (warpedCentre == 0.0)
        return 1.0;
    const auto ratio = warpedFrequency / warpedCentre;
    const auto real = 1.0 - ratio * ratio;
    return std::complex<double> { real, numeratorDamping * ratio }
           / std::complex<double> { real, denominatorDamping * ratio };
}

double PeakingStage::Response::magnitudeDb(double warpedFrequency) const noexcept
{
    return 20.0 * std::log10(std::abs(transfer(warpedFrequency)));
}

void PeakingStage::prepare(double rate, float frequency, float quality) noexcept
{
    frequencyFactor = supports(rate, frequency) ? static_cast<float>(prewarpFrequency(rate, frequency)) : 0.0f;
    q = quality;
    setSpeed(amplitude, 14.0f, rate);
    amplitude.setImmediate(1.0f);
    targetGain = 0.0f;
    cells = {};
}

void PeakingStage::configure(float gain, bool immediate) noexcept
{
    if (immediate || gain != targetGain)
    {
        targetGain = gain;
        update(amplitude, dbToGain(gain * 0.5f), immediate);
    }
}

Stereo PeakingStage::process(Stereo input) noexcept
{
    const auto g = frequencyFactor;
    if (g == 0.0f)
        return input;

    // Trapezoidal integration keeps the pole pair stable throughout a gain change.
    const auto a = amplitude.next();
    const auto k = 1.0f / (q * a);
    const auto coefficients = StateVariableFilter<float>::design(g, k);
    const auto bandMix = k * (a * a - 1.0f);
    for (std::size_t channel = 0; channel < input.size(); ++channel)
        input[channel] += bandMix * cells[channel].process(input[channel], coefficients).band;
    return input;
}
} // namespace cyfrin
