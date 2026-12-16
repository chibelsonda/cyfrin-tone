#include "features/effects/drive/BritishDistortion.h"

#include <algorithm>
#include <cmath>

namespace cyfrin
{
namespace
{
float clipDiodes(float value) noexcept
{
    constexpr float threshold = 0.36f;
    constexpr float knee = 0.40f;
    const auto magnitude = std::abs(value);
    const auto excess = std::clamp(magnitude - threshold, 0.0f, knee);
    const auto limited = std::min(magnitude, threshold) + excess * (1.0f - excess / (2.0f * knee));
    return std::copysign(limited, value);
}
} // namespace

void BritishDistortion::prepare(double rate, OversamplingMode mode) noexcept
{
    channels = {};
    oversampler.prepare(rate, mode);
    internalRate = rate * oversampler.factor();
    bandwidthCoefficient = lowpassCoefficient(10500.0f, internalRate);
    interstageCoefficient = lowpassCoefficient(280.0f, internalRate);
    outputCouplingCoefficient = lowpassCoefficient(16.0f, rate);
    for (auto* control : { &preampGain, &diodeGain, &tight, &tone, &level })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void BritishDistortion::configure(const Values& values, bool immediate) noexcept
{
    const auto drive = param(values, Param::britishDrive) * 0.01f;
    update(preampGain, dbToGain(6.0f + 28.0f * drive), immediate);
    update(diodeGain, 1.4f + 1.1f * drive, immediate);
    update(tight, lowpassCoefficient(55.0f + 3.6f * param(values, Param::britishTight), internalRate), immediate);
    update(tone, lowpassCoefficient(1250.0f + 72.0f * param(values, Param::britishTone), internalRate), immediate);
    update(level, dbToGain(param(values, Param::britishLevel)), immediate);
}

Stereo BritishDistortion::process(Stereo samples) noexcept
{
    constexpr float bias = 0.18f;
    const auto inputGain = preampGain.next();
    const auto interstageGain = diodeGain.next();
    const auto tightCoefficient = tight.next();
    const auto toneCoefficient = tone.next();
    const auto outputGain = level.next();

    auto output = oversampler.process(samples, [&](Stereo input)
    {
        for (std::size_t i = 0; i < input.size(); ++i)
        {
            auto& channel = channels[i];
            const auto coupled = input[i] - channel.inputCoupling.process(input[i], tightCoefficient);
            const auto bandwidthLimited = channel.preampBandwidth.process(coupled, bandwidthCoefficient);
            const auto preamp = saturate(bandwidthLimited * inputGain + bias) - saturate(bias);
            const auto voiced = preamp - channel.interstage.process(preamp, interstageCoefficient);
            const auto clipped = clipDiodes(voiced * interstageGain);
            input[i] = channel.tone.process(clipped, toneCoefficient);
        }
        return input;
    });
    for (std::size_t i = 0; i < samples.size(); ++i)
        output[i] = outputGain * (output[i] - channels[i].outputCoupling.process(output[i], outputCouplingCoefficient));
    return output;
}
} // namespace cyfrin
