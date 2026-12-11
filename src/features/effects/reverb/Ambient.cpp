#include "features/effects/reverb/Ambient.h"

namespace cyfrin
{
namespace
{
struct OnsetTap
{
    Stereo milliseconds;
    float gain;
};

constexpr std::array onsetTaps {
    OnsetTap { { 12.7f, 17.9f }, 0.02f }, OnsetTap { { 28.9f, 34.7f }, 0.04f },
    OnsetTap { { 47.9f, 54.1f }, 0.06f }, OnsetTap { { 71.3f, 80.9f }, 0.10f },
    OnsetTap { { 103.1f, 110.3f }, 0.15f }, OnsetTap { { 130.7f, 143.3f }, 0.18f },
    OnsetTap { { 162.1f, 173.3f }, 0.21f }, OnsetTap { { 196.7f, 211.1f }, 0.24f }
};
constexpr float maximumSize = 1.5f;
constexpr DiffusedReverbTank::DiffusionTimes diffuserTimes { 9.1f, 15.7f, 10.7f, 19.7f };
constexpr DiffusedReverbTank::DelayTimes tankTimes { 43.7f, 53.3f, 64.1f, 72.7f, 84.1f, 95.9f, 107.3f, 113.9f };
}

void Ambient::prepare(double sampleRate)
{
    samplesPerMillisecond = static_cast<float>(sampleRate / 1000.0);
    preDelay.prepare(samplesPerMillisecond, 20.0f, 201.0f);
    for (std::size_t channel = 0; channel < onsetLines.size(); ++channel)
    {
        const auto length = onsetTaps.back().milliseconds[channel] * maximumSize * samplesPerMillisecond;
        onsetLines[channel].prepare(static_cast<std::size_t>(length) + 4);
    }
    tank.prepare(sampleRate, diffuserTimes, tankTimes, 1.2f);
    setSpeed(size, 230.0f, sampleRate);
    output.prepare(sampleRate);
    reset();
}

void Ambient::reset() noexcept
{
    preDelay.reset();
    for (auto& line : onsetLines)
        line.reset();
    tank.reset();
    output.reset();
}

void Ambient::configure(const Values& values, bool immediate) noexcept
{
    preDelay.setTarget(1.0f + param(values, Param::ambientPreDelay) * samplesPerMillisecond, immediate);
    const auto scale = param(values, Param::ambientSize) * 0.01f;
    update(size, scale, immediate);
    tank.configure(scale, param(values, Param::ambientDecay), param(values, Param::ambientDiffusion),
                   param(values, Param::ambientModulation), param(values, Param::ambientDamping), immediate);
    output.configure(param(values, Param::ambientLowCut), param(values, Param::ambientHighCut),
                     param(values, Param::ambientWidth), param(values, Param::ambientMix), immediate);
}

Stereo Ambient::spreadInput(Stereo input, float scale) noexcept
{
    // Weight the later copies more heavily so the tank excitation builds gradually.
    const auto samples = scale * samplesPerMillisecond;
    Stereo spread {};
    for (std::size_t channel = 0; channel < spread.size(); ++channel)
    {
        auto& line = onsetLines[channel];
        for (const auto& tap : onsetTaps)
            spread[channel] += tap.gain * line.read(tap.milliseconds[channel] * samples);
        line.push(input[channel]);
    }
    return spread;
}

Stereo Ambient::process(Stereo input, float sendGain) noexcept
{
    preDelay.push({ input[0] * sendGain, input[1] * sendGain });
    const auto feed = preDelay.read({});
    const auto scale = size.next();
    auto wet = tank.process(spreadInput(feed, scale), scale);
    for (auto& sample : wet)
        sample *= 0.32f;
    return output.process(input, wet, sendGain);
}
} // namespace cyfrin
