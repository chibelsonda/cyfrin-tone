#include "features/effects/dynamics/NoiseSuppressor.h"

#include <algorithm>
#include <cmath>

namespace cyfrin
{
void NoiseSuppressor::prepare(double rate) noexcept
{
    *this = NoiseSuppressor {};
    sampleRate = rate;
    detector.prepare(rate);
    detector.configure(0.3f, 45.0f);
    openCoefficient = timeCoefficient(0.65f, rate);
    closeCoefficient = timeCoefficient(24.0f, rate);

    constexpr std::array mainsHz { 50.0, 60.0 };
    for (std::size_t mode = 0; mode < humFilters.size(); ++mode)
    {
        setSpeed(humMix[mode], 18.0f, rate);
        for (std::size_t i = 0; i < humFilters[mode].size(); ++i)
        {
            const auto frequency = mainsHz[mode] * static_cast<double>(i + 1);
            const auto bandwidth = i == 0 ? 3.6 : 2.4;
            auto& notch = humFilters[mode][i];
            notch.frequency = prewarpFrequency(rate, frequency);
            notch.damping = bandwidth / frequency;
        }
    }
    for (auto* control : { &hiss, &floor, &cutoff })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void NoiseSuppressor::configure(const Values& values, bool immediate) noexcept
{
    const auto selected = static_cast<int>(std::round(param(values, Param::suppressHum)));
    for (std::size_t mode = 0; mode < humMix.size(); ++mode)
        update(humMix[mode], selected == static_cast<int>(mode + 1) ? 1.0f : 0.0f, immediate);
    update(hiss, param(values, Param::suppressHiss), immediate);
    update(floor, param(values, Param::suppressFloor), immediate);
    update(cutoff, static_cast<float>(prewarpFrequency(sampleRate, param(values, Param::suppressCutoff))), immediate);
}

Stereo NoiseSuppressor::process(Stereo samples) noexcept
{
    const auto input = samples;
    for (std::size_t mode = 0; mode < humFilters.size(); ++mode)
    {
        // Keep both banks warm so live mode changes can crossfade at fixed frequencies.
        auto notched = input;
        for (auto& notch : humFilters[mode])
            notched = notch.stage.process(notched, notch.frequency, notch.damping, tapsFor(ResonantMode::notch));
        const auto amount = humMix[mode].next();
        for (std::size_t i = 0; i < samples.size(); ++i)
            samples[i] += amount * (notched[i] - input[i]);
    }

    const auto shelf = StateVariableFilter<float>::design(cutoff.next(), 1.41421356f);
    Stereo high {}, band {};
    for (std::size_t i = 0; i < samples.size(); ++i)
    {
        const auto split = hissFilters[i].process(samples[i], shelf);
        band[i] = shelf.k * split.band;
        high[i] = samples[i] - band[i] - split.low;
    }
    const auto levelDb = 20.0f * std::log10(std::max(detector.process(high), 1.0e-9f));
    const auto position = std::clamp((levelDb - floor.next()) / 16.0f, 0.0f, 1.0f);
    const auto opening = position * position * (3.0f - 2.0f * position);
    const auto target = hiss.next() * (1.0f - opening);
    const auto depth = attenuation.process(target, target < attenuation.value ? openCoefficient : closeCoefficient);

    const auto midGain = dbToGain(-0.5f * depth);
    const auto highGain = midGain * midGain;
    for (std::size_t i = 0; i < samples.size(); ++i)
        samples[i] += (highGain - 1.0f) * high[i] + (midGain - 1.0f) * band[i];
    return samples;
}
} // namespace cyfrin
