#include "features/effects/reverb/Spring.h"

#include <cmath>
#include <numbers>

namespace cyfrin
{
namespace
{
constexpr Stereo tankTimes { 34.7f, 41.9f };
constexpr Stereo pickupRatios { 0.54f, 0.60f };
constexpr std::array dispersionCenters { 420.0, 620.0, 910.0, 1240.0, 1650.0, 2200.0, 2900.0, 3650.0 };
constexpr std::array dispersionWidths { 48.0, 60.0, 72.0, 88.0, 108.0, 130.0, 152.0, 180.0 };
constexpr float maximumSize = 1.5f;
constexpr float maximumModulation = 0.30f;
}

void Spring::Dispersion::prepare(double frequency, double bandwidth, double sampleRate) noexcept
{
    const auto angle = 2.0 * std::numbers::pi / sampleRate;
    const auto radius = std::exp(-angle * bandwidth);
    a1 = static_cast<float>(-2.0 * radius * std::cos(angle * frequency));
    a2 = static_cast<float>(radius * radius);
    reset();
}

float Spring::Dispersion::process(float input) noexcept
{
    // Reversing the denominator coefficients changes group delay at each resonance.
    const auto output = a2 * input + memory[0];
    memory[0] = keepNormal(a1 * (input - output) + memory[1]);
    memory[1] = keepNormal(input - a2 * output);
    return output;
}

void Spring::prepare(double sampleRate)
{
    rate = sampleRate;
    samplesPerMillisecond = static_cast<float>(rate / 1000.0);
    preDelay.prepare(samplesPerMillisecond, 6.0f, 81.0f);
    for (std::size_t channel = 0; channel < tanks.size(); ++channel)
    {
        auto& tank = tanks[channel];
        const auto maximum = (tankTimes[channel] * maximumSize + maximumModulation) * samplesPerMillisecond;
        tank.line.prepare(static_cast<std::size_t>(maximum) + 4);
        const auto tuning = channel == 0 ? 1.0 : 1.08;
        for (std::size_t i = 0; i < tank.dispersion.size(); ++i)
            tank.dispersion[i].prepare(tuning * dispersionCenters[i], dispersionWidths[i], rate);
        setSpeed(tank.decay, 60.0f, rate);
    }
    motion.prepare(rate);
    motion.configure(0.73f, 100.0f, true);
    dcCoefficient = lowpassCoefficient(95.0f, rate);
    setSpeed(size, 120.0f, rate);
    for (auto* control : { &diffusion, &modulation, &dampingCoefficient })
        setSpeed(*control, 30.0f, rate);
    output.prepare(rate);
    reset();
}

void Spring::reset() noexcept
{
    preDelay.reset();
    for (auto& tank : tanks)
    {
        tank.line.reset();
        for (auto& stage : tank.dispersion)
            stage.reset();
        tank.damping = tank.dc = {};
    }
    output.reset();
}

void Spring::configure(const Values& values, bool immediate) noexcept
{
    preDelay.setTarget(1.0f + param(values, Param::springPreDelay) * samplesPerMillisecond, immediate);
    const auto scale = param(values, Param::springSize) * 0.01f;
    const auto rt60 = param(values, Param::springDecay);
    update(size, scale, immediate);
    for (std::size_t channel = 0; channel < tanks.size(); ++channel)
        update(tanks[channel].decay, std::pow(0.001f, 0.001f * tankTimes[channel] * scale / rt60), immediate);
    update(diffusion, param(values, Param::springDiffusion) * 0.01f, immediate);
    update(modulation, param(values, Param::springModulation) * 0.01f * maximumModulation * samplesPerMillisecond, immediate);
    update(dampingCoefficient, lowpassCoefficient(param(values, Param::springDamping), rate), immediate);
    output.configure(param(values, Param::springLowCut), param(values, Param::springHighCut),
                     param(values, Param::springWidth), param(values, Param::springMix), immediate);
}

Stereo Spring::process(Stereo input, float sendGain) noexcept
{
    preDelay.push({ input[0] * sendGain, input[1] * sendGain });
    const auto feed = preDelay.read({});
    const auto scale = size.next() * samplesPerMillisecond;
    const auto sweep = motion.next();
    const auto excursion = modulation.next();
    const auto damp = dampingCoefficient.next();
    Stereo returns, pickups, end;
    for (std::size_t channel = 0; channel < tanks.size(); ++channel)
    {
        auto& tank = tanks[channel];
        const auto length = scale * tankTimes[channel] + excursion * sweep[channel];
        end[channel] = tank.line.read(length);
        pickups[channel] = tank.line.read(length * pickupRatios[channel]);
        const auto reflected = end[channel] - tank.dc.process(end[channel], dcCoefficient);
        returns[channel] = tank.decay.next() * tank.damping.process(reflected, damp);
    }

    // An orthogonal rotation couples the two springs without raising loop gain.
    constexpr float direct = 0.9659258f;
    constexpr float cross = 0.2588190f;
    const Stereo reflected { direct * returns[0] + cross * returns[1], direct * returns[1] - cross * returns[0] };
    const auto scatter = diffusion.next();
    Stereo wet;
    for (std::size_t channel = 0; channel < tanks.size(); ++channel)
    {
        auto& tank = tanks[channel];
        const auto other = 1 - channel;
        const auto drive = 0.62f * saturate(feed[channel] + 0.18f * feed[other]) + reflected[channel];
        auto dispersed = drive;
        for (auto& stage : tank.dispersion)
            dispersed = stage.process(dispersed);
        tank.line.push(std::lerp(drive, dispersed, scatter));
        wet[channel] = 0.69f * pickups[channel] + 0.18f * pickups[other] - 0.27f * end[channel] + 0.21f * end[other];
    }
    return output.process(input, wet, sendGain);
}
} // namespace cyfrin
