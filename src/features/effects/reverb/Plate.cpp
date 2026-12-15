#include "features/effects/reverb/Plate.h"

#include <cmath>

namespace cyfrin
{
namespace
{
constexpr std::array inputTimes { std::array { 1.6f, 2.3f, 3.7f, 5.3f }, std::array { 1.9f, 2.9f, 4.1f, 6.1f } };
constexpr std::array tankDiffusionTimes { std::array { 5.1f, 9.7f }, std::array { 6.7f, 11.3f } };
constexpr Stereo modulatedTimes { 9.1f, 10.7f };
constexpr Stereo lateTimes { 44.9f, 52.3f };
constexpr float maximumSize = 1.5f;
constexpr float maximumModulation = 0.40f;
}

void Plate::prepare(double sampleRate)
{
    rate = sampleRate;
    samplesPerMillisecond = static_cast<float>(rate / 1000.0);
    preDelay.prepare(samplesPerMillisecond, 12.0f, 101.0f);
    const auto capacity = [this](float milliseconds)
    {
        return static_cast<std::size_t>(milliseconds * samplesPerMillisecond) + 4;
    };
    for (std::size_t channel = 0; channel < tanks.size(); ++channel)
    {
        auto& tank = tanks[channel];
        for (std::size_t stage = 0; stage < inputDiffusers[channel].size(); ++stage)
            inputDiffusers[channel][stage].prepare(capacity(inputTimes[channel][stage]));
        for (std::size_t stage = 0; stage < tank.diffusers.size(); ++stage)
            tank.diffusers[stage].prepare(capacity(tankDiffusionTimes[channel][stage]));
        tank.modulated.prepare(capacity(modulatedTimes[channel] * maximumSize + maximumModulation));
        tank.late.prepare(capacity(lateTimes[channel] * maximumSize));
        setSpeed(tank.decay, 60.0f, rate);
    }

    motion.prepare(rate);
    motion.configure(0.57f, 50.0f, true);
    dcCoefficient = lowpassCoefficient(48.0f, rate);
    setSpeed(size, 120.0f, rate);
    for (auto* control : { &diffusion, &modulation, &dampingCoefficient })
        setSpeed(*control, 30.0f, rate);
    output.prepare(rate);
    reset();
}

void Plate::reset() noexcept
{
    preDelay.reset();
    for (std::size_t channel = 0; channel < tanks.size(); ++channel)
    {
        auto& tank = tanks[channel];
        for (auto& stage : inputDiffusers[channel])
            stage.reset();
        for (auto& stage : tank.diffusers)
            stage.reset();
        tank.modulated.reset();
        tank.late.reset();
        tank.damping = tank.dc = {};
    }
    output.reset();
}

void Plate::configure(const Values& values, bool immediate) noexcept
{
    preDelay.setTarget(1.0f + param(values, Param::platePreDelay) * samplesPerMillisecond, immediate);
    const auto scale = param(values, Param::plateSize) * 0.01f;
    const auto rt60 = param(values, Param::plateDecay);
    update(size, scale, immediate);
    for (std::size_t channel = 0; channel < tanks.size(); ++channel)
    {
        const auto fixed = tankDiffusionTimes[channel][0] + tankDiffusionTimes[channel][1];
        const auto milliseconds = fixed + scale * (modulatedTimes[channel] + lateTimes[channel]);
        update(tanks[channel].decay, std::pow(0.001f, 0.001f * milliseconds / rt60), immediate);
    }
    update(diffusion, param(values, Param::plateDiffusion) * 0.0072f, immediate);
    update(modulation, param(values, Param::plateModulation) * 0.01f * maximumModulation * samplesPerMillisecond, immediate);
    update(dampingCoefficient, lowpassCoefficient(param(values, Param::plateDamping), rate), immediate);
    output.configure(param(values, Param::plateLowCut), param(values, Param::plateHighCut),
                     param(values, Param::plateWidth), param(values, Param::plateMix), immediate);
}

// The caller can close the send while this network keeps circulating its existing tail.
Stereo Plate::process(Stereo input, float sendGain) noexcept
{
    // Writing first allows the minimum tap of one sample to play the current input.
    preDelay.push({ input[0] * sendGain, input[1] * sendGain });
    auto feed = preDelay.read({});
    const auto scatter = diffusion.next();
    const auto scale = size.next() * samplesPerMillisecond;
    const auto damp = dampingCoefficient.next();
    const Stereo lengths { scale * lateTimes[0], scale * lateTimes[1] };
    Stereo returns, wet;
    for (std::size_t channel = 0; channel < tanks.size(); ++channel)
    {
        const auto other = 1 - channel;
        for (std::size_t stage = 0; stage < inputDiffusers[channel].size(); ++stage)
            feed[channel] = inputDiffusers[channel][stage].allPass(feed[channel], inputTimes[channel][stage] * samplesPerMillisecond, scatter);
        auto& tank = tanks[channel];
        const auto& opposite = tanks[other];
        const auto delayed = tank.late.read(lengths[channel]);
        returns[channel] = tank.decay.next() * tank.damping.process(delayed - tank.dc.process(delayed, dcCoefficient), damp);
        wet[channel] = 0.29f * tank.late.read(0.27f * lengths[channel])
                     - 0.22f * opposite.late.read(0.43f * lengths[other])
                     + 0.20f * tank.late.read(0.68f * lengths[channel])
                     + 0.17f * opposite.late.read(0.79f * lengths[other]);
    }
    const auto sweep = motion.next();
    const auto excursion = modulation.next();
    for (std::size_t channel = 0; channel < tanks.size(); ++channel)
    {
        auto& tank = tanks[channel];
        const auto other = 1 - channel;
        // Read both returns before writing the cross-coupled feedback loop.
        auto drive = 0.48f * (feed[channel] + 0.18f * feed[other]) + returns[other];
        for (std::size_t stage = 0; stage < tank.diffusers.size(); ++stage)
            drive = tank.diffusers[stage].allPass(drive, tankDiffusionTimes[channel][stage] * samplesPerMillisecond, 0.55f);
        const auto delayed = tank.modulated.read(scale * modulatedTimes[channel] + excursion * sweep[channel]);
        tank.modulated.push(drive);
        tank.late.push(delayed);
        wet[channel] = 1.5f * (wet[channel] + 0.32f * delayed);
    }
    return output.process(input, wet, sendGain);
}
} // namespace cyfrin
