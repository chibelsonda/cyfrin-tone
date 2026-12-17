#include "features/effects/modulation/RedvaleChorus.h"

#include <cmath>

namespace cyfrin
{
void RedvaleChorus::prepare(double sampleRate)
{
    samplesPerMillisecond = static_cast<float>(sampleRate / 1000.0);
    const auto maximumDelay = parameters[index(Param::redvaleChorusDelay)].maximum
                            + parameters[index(Param::redvaleChorusDepth)].maximum;
    const auto capacity = static_cast<std::size_t>(std::ceil(maximumDelay * samplesPerMillisecond)) + 4;
    for (auto& channel : channels)
    {
        channel.line.prepare(capacity);
        channel.shelf = channel.firstLowPass = channel.secondLowPass = {};
    }

    shelfCoefficient = lowpassCoefficient(410.0f, sampleRate);
    lowPassCoefficient = lowpassCoefficient(9000.0f, sampleRate);
    lfo.prepare(sampleRate);
    for (auto* control : { &center, &depth, &mix })
        setSpeed(*control, 20.0f, sampleRate);
    configure(defaults(), true);
}

void RedvaleChorus::configure(const Values& values, bool immediate) noexcept
{
    // Use one cosine for both audio channels. Each pair uses opposite signs.
    lfo.configure(param(values, Param::redvaleChorusRate), 100.0f, immediate);
    update(center, param(values, Param::redvaleChorusDelay) * samplesPerMillisecond, immediate);
    update(depth, param(values, Param::redvaleChorusDepth) * samplesPerMillisecond, immediate);
    update(mix, 0.01f * param(values, Param::redvaleChorusMix), immediate);
}

Stereo RedvaleChorus::process(Stereo input) noexcept
{
    const auto delay = center.next();
    const auto swing = depth.next() * lfo.next().front();
    const auto amount = mix.next();
    for (std::size_t i = 0; i < channels.size(); ++i)
    {
        auto& channel = channels[i];
        const auto wet = channel.line.readCubic(delay - swing) + channel.line.readCubic(delay + swing);
        // Both taps have the same reduced bass and rolled-off top end.
        const auto shelved = input[i] - 0.44f * channel.shelf.process(input[i], shelfCoefficient);
        const auto filtered = channel.firstLowPass.process(shelved, lowPassCoefficient);
        channel.line.push(channel.secondLowPass.process(filtered, lowPassCoefficient));
        input[i] += wet * amount;
    }
    return input;
}
} // namespace cyfrin
