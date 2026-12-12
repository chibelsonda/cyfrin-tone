#include "features/effects/drive/TapeSaturation.h"

#include <algorithm>
#include <cmath>

namespace cyfrin
{
void TapeSaturation::prepare(double rate) noexcept
{
    sampleRate = rate;
    channels = {};
    const auto recordRate = rate * CausalOversampler::factor;
    inputCoefficient = lowpassCoefficient(31.0f, recordRate);
    emphasisCoefficient = lowpassCoefficient(2700.0f, recordRate);
    outputCoefficient = lowpassCoefficient(18.0f, rate);
    oversampler.prepare(rate);
    headBump.prepare(rate, 95.0f, 0.85f);
    for (auto* control : { &drive, &wear, &level })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void TapeSaturation::configure(const Values& values, bool immediate) noexcept
{
    update(drive, dbToGain(0.22f * param(values, Param::tapeSaturationDrive)), immediate);
    const auto cutoff = std::lerp(11800.0f, 2300.0f, param(values, Param::tapeSaturationWear) * 0.01f);
    update(wear, lowpassCoefficient(cutoff, sampleRate), immediate);
    update(level, dbToGain(param(values, Param::tapeSaturationLevel)), immediate);
    headBump.configure(param(values, Param::tapeSaturationBump), immediate);
}

Stereo TapeSaturation::process(Stereo samples) noexcept
{
    constexpr float coercivity = 0.17f;
    const auto recordGain = drive.next();
    auto output = oversampler.process(samples, [&](Stereo input)
    {
        for (std::size_t i = 0; i < input.size(); ++i)
        {
            auto& channel = channels[i];
            const auto coupled = input[i] - channel.inputCoupling.process(input[i], inputCoefficient);
            const auto highs = coupled - channel.recordEmphasis.process(coupled, emphasisCoefficient);
            const auto target = saturate(recordGain * (coupled + 0.24f * highs));
            // Remanence holds until the field travels beyond the coercive band.
            channel.remanence = std::clamp(channel.remanence, target - coercivity, target + coercivity);
            input[i] = std::lerp(target, channel.remanence, 0.12f);
        }
        return input;
    });

    output = headBump.process(output);
    const auto loss = wear.next();
    const auto outputGain = level.next();
    for (std::size_t i = 0; i < output.size(); ++i)
    {
        auto& channel = channels[i];
        const auto filtered = channel.playbackLoss.process(output[i], loss);
        output[i] = (filtered - channel.outputCoupling.process(filtered, outputCoefficient)) * outputGain;
    }
    return output;
}
} // namespace cyfrin
