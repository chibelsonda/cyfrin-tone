#include "features/effects/reverb/ReverseReverb.h"

namespace cyfrin
{
namespace
{
constexpr DiffusedReverbTank::DiffusionTimes diffuserTimes { 4.1f, 7.3f, 5.3f, 8.9f };
constexpr DiffusedReverbTank::DelayTimes tankTimes { 16.1f, 19.3f, 23.9f, 27.7f, 31.1f, 34.9f, 39.1f, 43.3f };
}

void ReverseReverb::prepare(double sampleRate)
{
    samplesPerMillisecond = static_cast<float>(sampleRate / 1000.0);
    preDelay.prepare(samplesPerMillisecond, 12.0f, 121.0f);
    tank.prepare(sampleRate, diffuserTimes, tankTimes);
    reverse.prepare(sampleRate, 720.0f, 1600.0f);
    setSpeed(size, 180.0f, sampleRate);
    output.prepare(sampleRate);
    reset();
}

void ReverseReverb::reset() noexcept
{
    preDelay.reset();
    tank.reset();
    reverse.reset();
    output.reset();
}

void ReverseReverb::configure(const Values& values, bool immediate) noexcept
{
    preDelay.setTarget(1.0f + param(values, Param::reverseReverbPreDelay) * samplesPerMillisecond, immediate);
    const auto scale = param(values, Param::reverseReverbSize) * 0.01f;
    update(size, scale, immediate);
    tank.configure(scale, param(values, Param::reverseReverbDecay), param(values, Param::reverseReverbDiffusion),
                   param(values, Param::reverseReverbModulation), param(values, Param::reverseReverbDamping), immediate);
    reverse.configure(param(values, Param::reverseReverbLength), immediate);
    output.configure(param(values, Param::reverseReverbLowCut), param(values, Param::reverseReverbHighCut),
                     param(values, Param::reverseReverbWidth), param(values, Param::reverseReverbMix), immediate);
}

Stereo ReverseReverb::process(Stereo input, float sendGain) noexcept
{
    preDelay.push({ input[0] * sendGain, input[1] * sendGain });
    const auto forward = tank.process(preDelay.read({}), size.next());
    auto wet = reverse.read();
    reverse.push(forward);
    for (auto& sample : wet)
        sample *= 0.33f;
    return output.process(input, wet, sendGain);
}
} // namespace cyfrin
