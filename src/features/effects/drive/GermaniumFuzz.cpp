#include "features/effects/drive/GermaniumFuzz.h"

#include <cmath>

namespace cyfrin
{
void GermaniumFuzz::prepare(double rate, OversamplingMode mode) noexcept
{
    sampleRate = rate;
    channels = {};
    oversampler.prepare(rate, mode);
    const auto internalRate = rate * oversampler.factor();
    inputCoefficient = lowpassCoefficient(35.0f, internalRate);
    heatingCoefficient = timeCoefficient(520.0f, internalRate);
    outputCoefficient = lowpassCoefficient(16.0f, rate);
    for (auto* control : { &fuzz, &bias, &tone, &level })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void GermaniumFuzz::configure(const Values& values, bool immediate) noexcept
{
    update(fuzz, dbToGain(10.0f + 0.33f * param(values, Param::germaniumFuzzDrive)), immediate);
    const auto temperature = param(values, Param::germaniumFuzzTemperature);
    const auto leakage = std::exp2((temperature - 24.0f) / 9.0f);
    update(bias, 0.14f + 0.13f * leakage, immediate);
    const auto cutoff = std::lerp(1500.0f, 7900.0f, param(values, Param::germaniumFuzzTone) * 0.01f);
    update(tone, lowpassCoefficient(cutoff, sampleRate), immediate);
    update(level, dbToGain(param(values, Param::germaniumFuzzLevel)), immediate);
}

Stereo GermaniumFuzz::process(Stereo samples) noexcept
{
    const auto gain = fuzz.next();
    const auto ambientBias = bias.next();
    auto output = oversampler.process(samples, [&](Stereo input)
    {
        for (std::size_t i = 0; i < input.size(); ++i)
        {
            auto& channel = channels[i];
            const auto coupled = input[i] - channel.inputCoupling.process(input[i], inputCoefficient);
            const auto driven = gain * coupled;
            const auto squared = driven * driven;
            const auto power = squared / (1.0f + squared);
            const auto operatingPoint = ambientBias + 0.35f * channel.heating.process(power, heatingCoefficient);
            // atan(driven + operatingPoint) - atan(operatingPoint) removes the idle output.
            input[i] = 0.37f * std::atan2(driven, 1.0f + operatingPoint * (operatingPoint + driven));
        }
        return input;
    });
    const auto toneCoefficient = tone.next();
    const auto outputGain = level.next();
    for (std::size_t i = 0; i < output.size(); ++i)
    {
        auto& channel = channels[i];
        const auto filtered = channel.tone.process(output[i], toneCoefficient);
        output[i] = (filtered - channel.outputCoupling.process(filtered, outputCoefficient)) * outputGain;
    }
    return output;
}
} // namespace cyfrin
