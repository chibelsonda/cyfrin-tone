#include "features/effects/drive/ModernDistortion.h"

#include <cmath>

namespace cyfrin
{
namespace
{
constexpr float butterworthDamping = 1.41421356f;

float clipUpperBand(float input) noexcept
{
    const auto rail = input >= 0.0f ? 0.59f : 0.41f;
    return std::copysign(-rail * std::expm1(-std::abs(input) / rail), input);
}
} // namespace

void ModernDistortion::prepare(double rate, OversamplingMode mode) noexcept
{
    channels = {};
    oversampler.prepare(rate, mode);
    internalRate = rate * oversampler.factor();
    interstageCoefficient = lowpassCoefficient(1100.0f, internalRate);
    presenceCoefficient = lowpassCoefficient(2900.0f, rate);
    outputCoefficient = lowpassCoefficient(17.0f, rate);
    contour.prepare(rate, 820.0f, 1.05f);
    for (auto* control : { &drive, &crossover, &bassLevel, &presence, &level })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void ModernDistortion::configure(const Values& values, bool immediate) noexcept
{
    const auto tight = param(values, Param::modernTight) * 0.01f;
    update(drive, dbToGain(12.0f + 0.32f * param(values, Param::modernDrive)), immediate);
    update(crossover, static_cast<float>(prewarpFrequency(internalRate, std::lerp(125.0f, 510.0f, tight))), immediate);
    update(bassLevel, std::lerp(0.95f, 0.56f, tight), immediate);
    contour.configure(param(values, Param::modernContour), immediate);
    update(presence, dbToGain(param(values, Param::modernPresence)) - 1.0f, immediate);
    update(level, dbToGain(param(values, Param::modernLevel)), immediate);
}

Stereo ModernDistortion::process(Stereo samples) noexcept
{
    const auto gain = drive.next();
    const auto split = StateVariableFilter<float>::design(crossover.next(), butterworthDamping);
    const auto bass = bassLevel.next();
    auto output = oversampler.process(samples, [&](Stereo input)
    {
        for (std::size_t i = 0; i < input.size(); ++i)
        {
            auto& channel = channels[i];
            const auto [band, low] = channel.crossover.process(input[i], split);
            const auto high = input[i] - split.k * band - low;
            const auto first = clipUpperBand(gain * high);
            const auto voiced = first - 0.4f * channel.interstage.process(first, interstageCoefficient);
            const auto bassLimited = low / (1.0f + 2.0f * std::abs(low));
            input[i] = 0.55f * saturate(2.25f * voiced) + bass * bassLimited;
        }
        return input;
    });
    for (std::size_t i = 0; i < output.size(); ++i)
        output[i] -= channels[i].outputCoupling.process(output[i], outputCoefficient);
    output = contour.process(output);
    const auto shelf = presence.next();
    const auto outputGain = level.next();
    for (std::size_t i = 0; i < output.size(); ++i)
    {
        const auto highBand = output[i] - channels[i].presenceLow.process(output[i], presenceCoefficient);
        output[i] = (output[i] + shelf * highBand) * outputGain;
    }
    return output;
}
} // namespace cyfrin
