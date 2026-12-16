#include "features/effects/drive/MetalDistortion.h"

#include <algorithm>
#include <cmath>

namespace cyfrin
{
void MetalDistortion::prepare(double sampleRate, OversamplingMode mode) noexcept
{
    channels = {};
    rate = sampleRate;
    oversampler.prepare(rate, mode);
    const auto internalRate = rate * oversampler.factor();
    emphasisCoefficient = lowpassCoefficient(720.0f, internalRate);
    interstageCoefficient = lowpassCoefficient(185.0f, internalRate);
    outputCoefficient = lowpassCoefficient(17.0f, rate);
    slewStep = static_cast<float>(18000.0 / internalRate);
    scoop.prepare(rate);
    for (auto* control : { &drive, &tight, &edge, &level })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void MetalDistortion::configure(const Values& values, bool immediate) noexcept
{
    update(drive, dbToGain(13.0f + 0.31f * param(values, Param::metalDrive)), immediate);
    const auto inputCut = std::lerp(65.0f, 420.0f, param(values, Param::metalTight) * 0.01f);
    update(tight, static_cast<float>(prewarpFrequency(rate * oversampler.factor(), inputCut)), immediate);
    scoop.configure(PeakingFilter::design(rate, param(values, Param::metalScoopFrequency), 1.25f,
                                        -param(values, Param::metalScoop)), immediate);
    update(edge, lowpassCoefficient(std::lerp(1700.0f, 10800.0f, param(values, Param::metalEdge) * 0.01f), rate), immediate);
    update(level, dbToGain(param(values, Param::metalLevel)), immediate);
}

Stereo MetalDistortion::process(Stereo samples) noexcept
{
    const auto gain = drive.next();
    const auto inputCut = StateVariableFilter<float>::design(tight.next(), 1.41421356f);
    auto output = oversampler.process(samples, [&](Stereo input)
    {
        for (std::size_t i = 0; i < input.size(); ++i)
        {
            auto& channel = channels[i];
            const auto [band, low] = channel.inputFilter.process(input[i], inputCut);
            const auto high = input[i] - inputCut.k * band - low;
            const auto emphasis = high - channel.emphasis.process(high, emphasisCoefficient);
            const auto clipped = std::tanh(gain * (high + 0.65f * emphasis));
            const auto coupled = clipped - channel.interstage.process(clipped, interstageCoefficient);
            const auto target = std::clamp(1.55f * coupled, -0.63f, 0.63f);
            // The clipped output stage has a finite slew rate at either rail.
            channel.outputStage += std::clamp(target - channel.outputStage, -slewStep, slewStep);
            input[i] = 0.78f * channel.outputStage;
        }
        return input;
    });
    output = scoop.process(output);
    const auto tone = edge.next();
    const auto outputGain = level.next();
    for (std::size_t i = 0; i < output.size(); ++i)
    {
        auto& channel = channels[i];
        const auto filtered = channel.edge.process(output[i], tone);
        output[i] = (filtered - channel.outputCoupling.process(filtered, outputCoefficient)) * outputGain;
    }
    return output;
}
} // namespace cyfrin
