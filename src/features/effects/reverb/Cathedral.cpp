#include "features/effects/reverb/Cathedral.h"

namespace cyfrin
{
namespace
{
constexpr StereoRoomReflections::Geometry geometry {
    { 30.0f, 16.0f, 21.0f }, { 0.90f, 0.87f, 0.82f },
    { StereoRoomReflections::Point { 4.1f, 6.5f, 4.4f }, { 4.3f, 9.7f, 4.7f } },
    { StereoRoomReflections::Point { 17.3f, 5.55f, 5.7f }, { 17.5f, 10.65f, 6.2f } }
};
constexpr DiffusedReverbTank::DiffusionTimes diffuserTimes { 9.7f, 16.3f, 11.3f, 19.1f };
constexpr DiffusedReverbTank::DelayTimes tankTimes { 51.1f, 57.7f, 65.9f, 72.7f, 80.3f, 89.3f, 97.7f, 106.1f };
}

void Cathedral::prepare(double sampleRate)
{
    samplesPerMillisecond = static_cast<float>(sampleRate / 1000.0);
    preDelay.prepare(samplesPerMillisecond, 36.0f, 181.0f);
    reflections.prepare(sampleRate, geometry, 18);
    tank.prepare(sampleRate, diffuserTimes, tankTimes);
    setSpeed(size, 180.0f, sampleRate);
    output.prepare(sampleRate);
    reset();
}

void Cathedral::reset() noexcept
{
    preDelay.reset();
    reflections.reset();
    tank.reset();
    output.reset();
}

void Cathedral::configure(const Values& values, bool immediate) noexcept
{
    preDelay.setTarget(1.0f + param(values, Param::cathedralPreDelay) * samplesPerMillisecond, immediate);
    const auto scale = param(values, Param::cathedralSize) * 0.01f;
    update(size, scale, immediate);
    tank.configure(scale, param(values, Param::cathedralDecay), param(values, Param::cathedralDiffusion),
                   param(values, Param::cathedralModulation), param(values, Param::cathedralDamping), immediate);
    output.configure(param(values, Param::cathedralLowCut), param(values, Param::cathedralHighCut),
                     param(values, Param::cathedralWidth), param(values, Param::cathedralMix), immediate);
}

Stereo Cathedral::process(Stereo input, float sendGain) noexcept
{
    preDelay.push({ input[0] * sendGain, input[1] * sendGain });
    const auto feed = preDelay.read({});
    const auto scale = size.next();
    auto wet = reflections.process(feed, scale);
    const auto tail = tank.process(feed, scale);
    for (std::size_t channel = 0; channel < wet.size(); ++channel)
        wet[channel] += 0.29f * tail[channel];
    return output.process(input, wet, sendGain);
}
} // namespace cyfrin
