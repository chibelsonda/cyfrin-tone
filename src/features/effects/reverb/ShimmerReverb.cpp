#include "features/effects/reverb/ShimmerReverb.h"

namespace cyfrin
{
namespace
{
constexpr Stereo octaveReturnTimes { 137.0f, 157.0f };
constexpr DiffusedReverbTank::DiffusionTimes diffuserTimes { 7.3f, 13.1f, 8.9f, 15.1f };
constexpr DiffusedReverbTank::DelayTimes tankTimes { 37.1f, 45.7f, 54.1f, 62.9f, 73.3f, 79.7f, 87.7f, 98.3f };
}

void ShimmerReverb::prepare(double sampleRate)
{
    samplesPerMillisecond = static_cast<float>(sampleRate / 1000.0);
    preDelay.prepare(samplesPerMillisecond, 24.0f, 161.0f);
    pitch.prepare(sampleRate);
    for (std::size_t channel = 0; channel < octaveReturns.size(); ++channel)
    {
        octaveReturnTaps[channel] = octaveReturnTimes[channel] * samplesPerMillisecond;
        octaveReturns[channel].prepare(static_cast<std::size_t>(octaveReturnTaps[channel]) + 2);
    }
    tank.prepare(sampleRate, diffuserTimes, tankTimes, 0.65f);
    setSpeed(size, 180.0f, sampleRate);
    setSpeed(shimmer, 30.0f, sampleRate);
    output.prepare(sampleRate);
    reset();
}

void ShimmerReverb::reset() noexcept
{
    preDelay.reset();
    pitch.reset();
    for (auto& line : octaveReturns)
        line.reset();
    tank.reset();
    output.reset();
}

void ShimmerReverb::configure(const Values& values, bool immediate) noexcept
{
    preDelay.setTarget(1.0f + param(values, Param::shimmerReverbPreDelay) * samplesPerMillisecond, immediate);
    const auto scale = param(values, Param::shimmerReverbSize) * 0.01f;
    update(size, scale, immediate);
    update(shimmer, param(values, Param::shimmerReverbAmount) * 0.01f, immediate);
    tank.configure(scale, param(values, Param::shimmerReverbDecay), param(values, Param::shimmerReverbDiffusion),
                   param(values, Param::shimmerReverbModulation), param(values, Param::shimmerReverbDamping), immediate);
    output.configure(param(values, Param::shimmerReverbLowCut), param(values, Param::shimmerReverbHighCut),
                     param(values, Param::shimmerReverbWidth), param(values, Param::shimmerReverbMix), immediate);
}

Stereo ShimmerReverb::process(Stereo input, float sendGain) noexcept
{
    preDelay.push({ input[0] * sendGain, input[1] * sendGain });
    const auto feed = preDelay.read({});
    const auto amount = shimmer.next();
    // The octave loop is independent of the reverb feedback and has gain at most 0.42.
    const auto regeneration = 0.42f * amount;
    Stereo excitation;
    for (std::size_t channel = 0; channel < excitation.size(); ++channel)
        excitation[channel] = feed[channel] + regeneration * octaveReturns[channel].read(octaveReturnTaps[channel]);
    const auto shifted = pitch.process(excitation);
    for (std::size_t channel = 0; channel < excitation.size(); ++channel)
    {
        octaveReturns[channel].push(shifted[channel]);
        excitation[channel] = (1.0f - 0.25f * amount) * feed[channel] + 0.72f * amount * shifted[channel];
    }
    auto wet = tank.process(excitation, size.next());
    for (auto& sample : wet)
        sample *= 0.29f;
    return output.process(input, wet, sendGain);
}
} // namespace cyfrin
