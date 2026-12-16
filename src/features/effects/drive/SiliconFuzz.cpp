#include "features/effects/drive/SiliconFuzz.h"

#include <algorithm>
#include <cmath>

namespace cyfrin
{
namespace
{
float collectorCurrent(float base) noexcept
{
    const auto conducting = std::max(base, 0.0f);
    return std::min(conducting / (0.24f + conducting), 0.88f);
}
} // namespace

void SiliconFuzz::prepare(double rate, OversamplingMode mode) noexcept
{
    sampleRate = rate;
    channels = {};
    oversampler.prepare(rate, mode);
    const auto internalRate = rate * oversampler.factor();
    inputCoefficient = lowpassCoefficient(48.0f, internalRate);
    baseCoefficient = lowpassCoefficient(27.0f, internalRate);
    outputCoefficient = lowpassCoefficient(16.0f, rate);
    chargeAttack = timeCoefficient(2.1f, internalRate);
    chargeRelease = timeCoefficient(32.0f, internalRate);
    for (auto* control : { &fuzz, &bias, &tone, &level })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void SiliconFuzz::configure(const Values& values, bool immediate) noexcept
{
    update(fuzz, dbToGain(9.0f + 0.35f * param(values, Param::siliconFuzzDrive)), immediate);
    update(bias, param(values, Param::siliconFuzzBias) * 0.01f, immediate);
    const auto cutoff = std::lerp(1600.0f, 9000.0f, param(values, Param::siliconFuzzTone) * 0.01f);
    update(tone, lowpassCoefficient(cutoff, sampleRate), immediate);
    update(level, dbToGain(param(values, Param::siliconFuzzLevel)), immediate);
}

Stereo SiliconFuzz::process(Stereo samples) noexcept
{
    const auto gain = fuzz.next();
    const auto biasPosition = bias.next();
    const auto operatingPoint = std::lerp(-0.60f, 0.33f, biasPosition);
    const auto chargeDepth = std::lerp(0.50f, 0.14f, biasPosition);
    const auto idleCurrent = collectorCurrent(operatingPoint);
    auto output = oversampler.process(samples, [&](Stereo input)
    {
        for (std::size_t i = 0; i < input.size(); ++i)
        {
            auto& channel = channels[i];
            const auto coupled = input[i] - channel.inputCoupling.process(input[i], inputCoefficient);
            const auto firstCollector = -saturate(gain * coupled);
            const auto baseSignal = 1.78f * (firstCollector - channel.baseCoupling.process(firstCollector, baseCoefficient));
            const auto forward = std::max(baseSignal, 0.0f);
            // Positive excursions charge the coupling capacitor and shift the effective bias.
            const auto charge = channel.biasCharge.process(forward, forward > channel.biasCharge.value ? chargeAttack : chargeRelease);
            const auto current = collectorCurrent(operatingPoint + baseSignal - chargeDepth * charge);
            input[i] = idleCurrent - current;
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
