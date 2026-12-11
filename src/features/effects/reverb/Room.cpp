#include "features/effects/reverb/Room.h"

namespace cyfrin
{
namespace
{
constexpr std::array reflectionTimes { Stereo { 3.1f, 4.4f }, Stereo { 6.9f, 8.4f },
                                       Stereo { 11.7f, 14.1f }, Stereo { 17.3f, 19.7f } };
constexpr std::array reflectionGains { 0.32f, 0.21f, 0.12f, 0.065f };
constexpr std::array reflectionCrossfeed { 0.19f, 0.33f, -0.29f, 0.36f };
constexpr std::array diffuserTimes { 3.7f, 6.7f, 4.9f, 7.9f };
constexpr std::array tankTimes { 11.6f, 13.9f, 17.3f, 19.7f, 23.9f, 27.1f, 29.3f, 31.7f };
constexpr float maximumSize = 1.5f;
}

void Room::prepare(double sampleRate)
{
    samplesPerMillisecond = static_cast<float>(sampleRate / 1000.0);
    preDelay.prepare(samplesPerMillisecond, 8.0f, 81.0f);
    for (std::size_t channel = 0; channel < reflectionLines.size(); ++channel)
    {
        const auto length = reflectionTimes.back()[channel] * maximumSize * samplesPerMillisecond;
        reflectionLines[channel].prepare(static_cast<std::size_t>(length) + 4);
    }
    tank.prepare(sampleRate, diffuserTimes, tankTimes);
    setSpeed(size, 120.0f, sampleRate);
    output.prepare(sampleRate);
    reset();
}

void Room::reset() noexcept
{
    preDelay.reset();
    for (auto& line : reflectionLines)
        line.reset();
    tank.reset();
    output.reset();
}

void Room::configure(const Values& values, bool immediate) noexcept
{
    // The input is written before reading, so a one-sample tap has zero pre-delay.
    preDelay.setTarget(1.0f + param(values, Param::roomPreDelay) * samplesPerMillisecond, immediate);
    const auto scale = param(values, Param::roomSize) * 0.01f;
    update(size, scale, immediate);
    tank.configure(scale, param(values, Param::roomDecay), param(values, Param::roomDiffusion),
                   param(values, Param::roomModulation), param(values, Param::roomDamping), immediate);
    output.configure(param(values, Param::roomLowCut), param(values, Param::roomHighCut),
                     param(values, Param::roomWidth), param(values, Param::roomMix), immediate);
}

Stereo Room::earlyReflections(Stereo input, float scale) noexcept
{
    Stereo reflections {};
    for (std::size_t tap = 0; tap < reflectionTimes.size(); ++tap)
        for (std::size_t channel = 0; channel < input.size(); ++channel)
        {
            const auto time = reflectionTimes[tap][channel] * scale * samplesPerMillisecond;
            const auto own = reflectionLines[channel].read(time);
            const auto other = reflectionLines[1 - channel].read(time);
            reflections[channel] += reflectionGains[tap] * (own + reflectionCrossfeed[tap] * other);
        }
    for (std::size_t channel = 0; channel < input.size(); ++channel)
        reflectionLines[channel].push(input[channel]);
    return reflections;
}

Stereo Room::process(Stereo input, float sendGain) noexcept
{
    preDelay.push({ input[0] * sendGain, input[1] * sendGain });
    const auto feed = preDelay.read({});
    const auto scale = size.next();
    auto wet = earlyReflections(feed, scale);
    const auto tail = tank.process(feed, scale);
    for (std::size_t channel = 0; channel < wet.size(); ++channel)
        wet[channel] += 0.22f * tail[channel];
    return output.process(input, wet, sendGain);
}
} // namespace cyfrin
