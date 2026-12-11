#include "features/effects/reverb/DiffusedReverbTank.h"

#include <cmath>

namespace cyfrin
{
namespace
{
constexpr std::array leftSigns { 1.0f, 1.0f, -1.0f, 1.0f, -1.0f, 1.0f, -1.0f, -1.0f };
constexpr std::array rightSigns { 1.0f, -1.0f, 1.0f, 1.0f, 1.0f, -1.0f, -1.0f, -1.0f };
constexpr float maximumSize = 1.5f;
}

void DiffusedReverbTank::prepare(double sampleRate, DiffusionTimes diffusionTimes, DelayTimes delayTimes,
                                float maximumModulationMilliseconds)
{
    rate = sampleRate;
    samplesPerMillisecond = static_cast<float>(rate / 1000.0);
    diffuserTimes = diffusionTimes;
    tankTimes = delayTimes;
    maximumModulation = maximumModulationMilliseconds;
    const auto capacity = [this](float milliseconds)
    {
        return static_cast<std::size_t>(milliseconds * samplesPerMillisecond) + 4;
    };
    for (std::size_t i = 0; i < diffusers.size(); ++i)
        diffusers[i].prepare(capacity(diffuserTimes[i]));
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        lines[i].prepare(capacity(tankTimes[i] * maximumSize + maximumModulation));
        setSpeed(decay[i], 60.0f, rate);
    }

    slowMotion.prepare(rate);
    slowMotion.configure(0.43f, 50.0f, true);
    fastMotion.prepare(rate);
    fastMotion.configure(0.71f, 50.0f, true);
    dcCoefficient = lowpassCoefficient(45.0f, rate);
    for (auto* control : { &diffusion, &modulation, &dampingCoefficient })
        setSpeed(*control, 30.0f, rate);
    reset();
}

void DiffusedReverbTank::reset() noexcept
{
    for (auto& line : diffusers)
        line.reset();
    for (auto& line : lines)
        line.reset();
    damping = dc = {};
}

void DiffusedReverbTank::configure(float scale, float rt60, float diffusionPercent, float modulationPercent,
                                  float dampingHz, bool immediate) noexcept
{
    for (std::size_t i = 0; i < decay.size(); ++i)
        update(decay[i], std::pow(0.001f, 0.001f * tankTimes[i] * scale / rt60), immediate);
    update(diffusion, diffusionPercent * 0.007f, immediate);
    update(modulation, modulationPercent * 0.01f * maximumModulation * samplesPerMillisecond, immediate);
    update(dampingCoefficient, lowpassCoefficient(dampingHz, rate), immediate);
}

Stereo DiffusedReverbTank::process(Stereo input, float scale) noexcept
{
    const auto scatter = diffusion.next();
    for (std::size_t channel = 0; channel < input.size(); ++channel)
        for (std::size_t stage = 0; stage < 2; ++stage)
        {
            const auto i = 2 * channel + stage;
            input[channel] = diffusers[i].allPass(input[channel], diffuserTimes[i] * samplesPerMillisecond, scatter);
        }

    const auto slow = slowMotion.next();
    const auto fast = fastMotion.next();
    const std::array motion { slow[0], fast[0], slow[1], fast[1], -slow[0], -fast[0], -slow[1], -fast[1] };
    const auto excursion = modulation.next();
    std::array<float, 8> taps;
    float sum = 0;
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        taps[i] = lines[i].read(tankTimes[i] * scale * samplesPerMillisecond + excursion * motion[i]);
        sum += taps[i];
    }

    const auto damp = dampingCoefficient.next();
    Stereo wet {};
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        // The Householder reflection is orthogonal and mixes the eight returns.
        const auto reflected = taps[i] - 0.25f * sum;
        const auto filtered = damping[i].process(reflected - dc[i].process(reflected, dcCoefficient), damp);
        const auto send = 0.23f * (leftSigns[i] * input[0] + rightSigns[i] * input[1]);
        lines[i].push(send + decay[i].next() * filtered);
        wet[0] += leftSigns[i] * taps[i];
        wet[1] += rightSigns[i] * taps[i];
    }
    return wet;
}
} // namespace cyfrin
