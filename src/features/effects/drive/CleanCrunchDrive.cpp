#include "features/effects/drive/CleanCrunchDrive.h"

#include <algorithm>
#include <cmath>

namespace cyfrin
{
namespace
{
float clipFeedback(float input, float headroom) noexcept
{
    const auto threshold = input < 0.0f ? 1.27f * headroom : headroom;
    const auto magnitude = std::abs(input);
    if (magnitude <= threshold)
        return input;

    constexpr float conductance = 8.0f;
    const auto excess = magnitude - threshold;
    // Solve excess = swing + conductance * swing^2 above the conduction threshold.
    const auto swing = 2.0f * excess / (1.0f + std::sqrt(1.0f + 4.0f * conductance * excess));
    return std::copysign(threshold + swing, input);
}
} // namespace

void CleanCrunchDrive::prepare(double rate) noexcept
{
    channels = {};
    const auto internalRate = rate * CausalOversampler::factor;
    inputCoefficient = lowpassCoefficient(33.0f, internalRate);
    feedbackCoefficient = lowpassCoefficient(215.0f, internalRate);
    outputCoefficient = lowpassCoefficient(16.0f, rate);
    toneCoefficient = lowpassCoefficient(2400.0f, rate);
    oversampler.prepare(rate);
    for (auto* control : { &drive, &headroom, &tone, &level })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void CleanCrunchDrive::configure(const Values& values, bool immediate) noexcept
{
    update(drive, dbToGain(0.22f * param(values, Param::cleanCrunchDrive)) - 1.0f, immediate);
    update(headroom, std::lerp(0.13f, 0.85f, param(values, Param::cleanCrunchHeadroom) * 0.01f), immediate);
    update(tone, dbToGain((param(values, Param::cleanCrunchTone) - 50.0f) * 0.16f) - 1.0f, immediate);
    update(level, dbToGain(param(values, Param::cleanCrunchLevel)), immediate);
}

Stereo CleanCrunchDrive::process(Stereo samples) noexcept
{
    const auto boost = drive.next();
    const auto limit = headroom.next();
    auto output = oversampler.process(samples, [&](Stereo input)
    {
        for (std::size_t i = 0; i < input.size(); ++i)
        {
            auto& channel = channels[i];
            const auto coupled = input[i] - channel.inputCoupling.process(input[i], inputCoefficient);
            const auto bass = channel.feedbackBass.process(coupled, feedbackCoefficient);
            const auto driven = coupled + boost * (coupled - 0.65f * bass);
            input[i] = clipFeedback(driven, limit);
        }
        return input;
    });

    const auto treble = tone.next();
    const auto outputGain = level.next();
    for (std::size_t i = 0; i < output.size(); ++i)
    {
        auto& channel = channels[i];
        const auto coupled = output[i] - channel.outputCoupling.process(output[i], outputCoefficient);
        const auto high = coupled - channel.toneLow.process(coupled, toneCoefficient);
        output[i] = (coupled + treble * high) * outputGain;
    }
    return output;
}
} // namespace cyfrin
