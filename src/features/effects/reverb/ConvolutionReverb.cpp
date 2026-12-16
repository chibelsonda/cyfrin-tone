#include "features/effects/reverb/ConvolutionReverb.h"

#include "features/effects/reverb/Chamber.h"

#include <cmath>
#include <numbers>
#include <span>

namespace cyfrin
{
namespace
{
constexpr std::array diffuserMs { 5.3f, 8.7f };
}

void ConvolutionReverb::prepare(double sampleRate, const Wave& impulse)
{
    rate = sampleRate;
    samplesPerMillisecond = static_cast<float>(rate / 1000.0);
    decayTimeScale = 1.0f / std::max(static_cast<float>(impulse.left.size()), 0.5f * static_cast<float>(rate));
    hasLateResponse = impulse.left.size() > earlySamples;
    for (std::size_t channel = 0; channel < early.size(); ++channel)
    {
        const std::span<const float> response = channel == 0 || impulse.right.empty() ? impulse.left : impulse.right;
        const auto headLength = std::min(response.size(), earlySamples);
        early[channel].prepare(response.first(headLength));
        if (hasLateResponse)
        {
            // The larger partition delay places the late response directly after the early one.
            const auto tail = response.subspan(headLength);
            late[channel].prepare(tail, tail.size());
        }
        diffusers[channel].prepare(static_cast<std::size_t>((2.0f * diffuserMs[channel]) * samplesPerMillisecond) + 4);
    }
    preDelay.prepare(samplesPerMillisecond, 12.0f, 122.0f);
    output.prepare(rate);
    for (auto* control : { &decay, &size, &damping, &diffusion, &modulation })
        setSpeed(*control, 45.0f, rate);
    reset();
}

void ConvolutionReverb::reset() noexcept
{
    for (std::size_t channel = 0; channel < early.size(); ++channel)
    {
        early[channel].reset(earlyPhase[channel]);
        late[channel].reset(latePhase[channel]);
    }
    for (auto& diffuser : diffusers)
        diffuser.reset();
    preDelay.reset();
    dampers = {};
    output.reset();
    phase = 0.0f;
    untilDecayUpdate = 0;
}

void ConvolutionReverb::staggerPartitions(std::size_t bank, std::size_t banks) noexcept
{
    const auto voices = banks * early.size();
    for (std::size_t channel = 0; channel < early.size(); ++channel)
    {
        const auto voice = bank * early.size() + channel;
        earlyPhase[channel] = voice * EarlyConvolver::partitionSize / voices;
        latePhase[channel] = voice * LateConvolver::partitionSize / voices;
    }
    reset();
}

void ConvolutionReverb::configure(const Values& values, bool immediate) noexcept
{
    preDelay.setTarget(1.0f + param(values, Param::convolutionReverbPreDelay) * samplesPerMillisecond, immediate);
    update(decay, param(values, Param::convolutionReverbDecay) * 0.01f, immediate);
    update(size, param(values, Param::convolutionReverbSize) * 0.01f, immediate);
    update(damping, lowpassCoefficient(param(values, Param::convolutionReverbDamping), rate), immediate);
    update(diffusion, param(values, Param::convolutionReverbDiffusion) * 0.01f, immediate);
    update(modulation, param(values, Param::convolutionReverbModulation) * 0.006f * samplesPerMillisecond, immediate);
    output.configure(param(values, Param::convolutionReverbLowCut), param(values, Param::convolutionReverbHighCut),
                     param(values, Param::convolutionReverbWidth), param(values, Param::convolutionReverbMix), immediate);
    if (immediate)
        untilDecayUpdate = 0;
}

void ConvolutionReverb::updateDecay(float amount) noexcept
{
    // At full Decay the impulse keeps its envelope. Shorter settings taper later partitions.
    constexpr float log60dB = -6.907755f;
    const auto slope = log60dB * (1.0f - amount) * decayTimeScale;
    const auto earlyStep = std::exp(slope * static_cast<float>(latency));
    const auto lateFirst = std::exp(slope * static_cast<float>(earlySamples));
    const auto lateStep = std::exp(slope * static_cast<float>(LateConvolver::partitionSize));
    for (std::size_t channel = 0; channel < early.size(); ++channel)
    {
        early[channel].setDecay(1.0f, earlyStep);
        late[channel].setDecay(lateFirst, lateStep);
    }
}

Stereo ConvolutionReverb::process(Stereo input, float sendGain) noexcept
{
    const auto amount = decay.next();
    if (untilDecayUpdate == 0)
    {
        updateDecay(amount);
        untilDecayUpdate = latency;
    }
    --untilDecayUpdate;
    const auto depth = modulation.next();
    const auto offset = depth == 0.0f ? 0.0f : depth * std::sin(phase * 2.0f * std::numbers::pi_v<float>);
    phase += static_cast<float>(0.47 / rate);
    if (phase >= 1.0f)
        phase -= 1.0f;
    preDelay.push({ input[0] * sendGain, input[1] * sendGain });
    const auto feed = preDelay.read({ depth + offset, depth - offset });
    const auto scale = size.next();
    const auto density = diffusion.next();
    const auto dampingCoefficient = damping.next();
    Stereo wet {};
    for (std::size_t channel = 0; channel < wet.size(); ++channel)
    {
        const auto scattered = diffusers[channel].allPass(feed[channel], diffuserMs[channel] * scale * samplesPerMillisecond, 0.57f);
        const auto excitation = std::lerp(feed[channel], scattered, density);
        wet[channel] = early[channel].process(excitation);
        if (hasLateResponse)
        {
            const auto tail = late[channel].process(excitation);
            wet[channel] += dampers[channel].process(tail, dampingCoefficient);
        }
    }
    return output.process(input, wet, sendGain);
}

Wave chamberImpulse(double rate)
{
    const auto length = static_cast<std::size_t>(rate * 1.5);
    Wave response { static_cast<unsigned>(std::lround(rate)), std::vector<float>(length), std::vector<float>(length) };
    Chamber chamber;
    chamber.prepare(rate);
    auto controls = defaults();
    controls[index(Param::chamberPreDelay)] = 0;
    controls[index(Param::chamberDecay)] = 1.45f;
    controls[index(Param::chamberModulation)] = 0;
    controls[index(Param::chamberMix)] = 100;
    chamber.configure(controls, true);
    for (std::size_t frame = 0; frame < length; ++frame)
    {
        const auto sample = frame == 0 ? 1.0f : 0.0f;
        const auto reflection = chamber.process({ sample, sample }, 1.0f);
        const auto taper = std::min(1.0f, static_cast<float>(static_cast<double>(length - frame - 1) / (0.030 * rate)));
        response.left[frame] = reflection[0] * taper;
        response.right[frame] = reflection[1] * taper;
    }
    return response;
}
} // namespace cyfrin
