#include "features/effects/reverb/Chamber.h"

namespace cyfrin
{
namespace
{
constexpr StereoRoomReflections::Geometry geometry {
    { 6.4f, 4.8f, 3.7f }, { 0.83f, 0.72f, 0.64f },
    { StereoRoomReflections::Point { 0.95f, 1.25f, 1.20f }, { 1.15f, 3.15f, 1.35f } },
    { StereoRoomReflections::Point { 4.35f, 2.12f, 1.50f }, { 4.48f, 2.65f, 1.58f } }
};
constexpr DiffusedReverbTank::DiffusionTimes diffuserTimes { 5.9f, 10.3f, 7.1f, 12.7f };
constexpr DiffusedReverbTank::DelayTimes tankTimes { 27.1f, 32.3f, 38.9f, 43.7f, 47.3f, 52.1f, 57.7f, 63.5f };
}

void Chamber::prepare(double sampleRate)
{
    samplesPerMillisecond = static_cast<float>(sampleRate / 1000.0);
    preDelay.prepare(samplesPerMillisecond, 15.0f, 121.0f);
    reflections.prepare(sampleRate, geometry, 12);
    tank.prepare(sampleRate, diffuserTimes, tankTimes);
    setSpeed(size, 120.0f, sampleRate);
    output.prepare(sampleRate);
    reset();
}

void Chamber::reset() noexcept
{
    preDelay.reset();
    reflections.reset();
    tank.reset();
    output.reset();
}

void Chamber::configure(const Values& values, bool immediate) noexcept
{
    preDelay.setTarget(1.0f + param(values, Param::chamberPreDelay) * samplesPerMillisecond, immediate);
    const auto scale = param(values, Param::chamberSize) * 0.01f;
    update(size, scale, immediate);
    tank.configure(scale, param(values, Param::chamberDecay), param(values, Param::chamberDiffusion),
                   param(values, Param::chamberModulation), param(values, Param::chamberDamping), immediate);
    output.configure(param(values, Param::chamberLowCut), param(values, Param::chamberHighCut),
                     param(values, Param::chamberWidth), param(values, Param::chamberMix), immediate);
}

Stereo Chamber::process(Stereo input, float sendGain) noexcept
{
    preDelay.push({ input[0] * sendGain, input[1] * sendGain });
    const auto feed = preDelay.read({});
    const auto scale = size.next();
    auto wet = reflections.process(feed, scale);
    const auto tail = tank.process(feed, scale);
    for (std::size_t channel = 0; channel < wet.size(); ++channel)
        wet[channel] += 0.26f * tail[channel];
    return output.process(input, wet, sendGain);
}
} // namespace cyfrin
