#include "features/effects/pitch/Octaver.h"

#include <cmath>
#include <numbers>

namespace cyfrin
{
namespace
{
float voice(double phase, float tone) noexcept
{
    const auto sine = static_cast<float>(std::sin(2.0 * std::numbers::pi * phase));
    const auto square = sine * sine;
    const auto third = sine * (3.0f - 4.0f * square);
    const auto fifth = sine * (5.0f + square * (16.0f * square - 20.0f));
    return sine + tone * (third / 3.0f + fifth / 5.0f);
}
} // namespace

void Octaver::prepare(double sampleRate) noexcept
{
    rate = sampleRate;
    channels = {};
    for (auto& channel : channels)
    {
        channel.tracker.prepare(rate);
        setSpeed(channel.increment, 5.0f, rate);
        setSpeed(channel.lock, 4.0f, rate);
    }
    for (auto* gain : { &dry, &octave, &sub, &tone })
        setSpeed(*gain, 14.0f, rate);
    configure(defaults(), true);
}

void Octaver::configure(const Values& values, bool immediate) noexcept
{
    update(dry, param(values, Param::octaverDry) * 0.01f, immediate);
    update(octave, param(values, Param::octaverOctave) * 0.01f, immediate);
    update(sub, param(values, Param::octaverSub) * 0.01f, immediate);
    update(tone, param(values, Param::octaverTone) * 0.01f, immediate);
}

Stereo Octaver::process(Stereo input) noexcept
{
    const auto dryGain = dry.next();
    const auto octaveGain = octave.next();
    const auto subGain = sub.next();
    const auto brightness = tone.next();
    for (std::size_t i = 0; i < channels.size(); ++i)
    {
        auto& channel = channels[i];
        const auto [pitch, level] = channel.tracker.process(input[i]);
        if (pitch > 0.0f)
            update(channel.increment, static_cast<float>(pitch / (4.0 * rate)), channel.lock.current < 0.01f);
        channel.lock.target = pitch > 0.0f ? 1.0f : 0.0f;
        channel.phase += channel.increment.next();
        if (channel.phase >= 1.0)
            channel.phase -= 1.0;
        const auto wet = octaveGain * voice(2.0 * channel.phase, brightness) + subGain * voice(channel.phase, brightness);
        input[i] = dryGain * input[i] + level * channel.lock.next() * wet;
    }
    return input;
}
} // namespace cyfrin
