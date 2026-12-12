#include "features/effects/drive/TubeSaturation.h"

#include <algorithm>
#include <cmath>

namespace cyfrin
{
namespace
{
float plateCurrent(float grid) noexcept
{
    constexpr float feedback = 0.62f;
    const auto voltage = std::clamp(grid, 0.0f, 24.0f);
    auto node = voltage / (1.0f + feedback * std::sqrt(voltage));
    // Solve node + feedback * node^(3/2) = voltage for the loaded triode.
    for (int iteration = 0; iteration < 4; ++iteration)
    {
        const auto root = std::sqrt(node);
        const auto load = feedback * root;
        node -= (node * (1.0f + load) - voltage) / (1.0f + 1.5f * load);
    }
    return node * std::sqrt(node);
}

float plateSwing(float current, float rail) noexcept
{
    return rail * current / (rail + current);
}
} // namespace

void TubeSaturation::prepare(double rate) noexcept
{
    sampleRate = rate;
    channels = {};
    const auto internalRate = rate * CausalOversampler::factor;
    inputCoefficient = lowpassCoefficient(38.0f, internalRate);
    outputCoefficient = lowpassCoefficient(16.0f, rate);
    supplyAttack = timeCoefficient(9.0f, internalRate);
    supplyRecovery = timeCoefficient(140.0f, internalRate);
    oversampler.prepare(rate);
    for (auto* control : { &drive, &bias, &sag, &tone, &level })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void TubeSaturation::configure(const Values& values, bool immediate) noexcept
{
    update(drive, dbToGain(0.22f * param(values, Param::tubeSaturationDrive)), immediate);
    update(bias, std::lerp(0.30f, 1.25f, param(values, Param::tubeSaturationBias) * 0.01f), immediate);
    update(sag, param(values, Param::tubeSaturationSag) * 0.046f, immediate);
    const auto cutoff = std::lerp(2200.0f, 10400.0f, param(values, Param::tubeSaturationTone) * 0.01f);
    update(tone, lowpassCoefficient(cutoff, sampleRate), immediate);
    update(level, dbToGain(param(values, Param::tubeSaturationLevel)), immediate);
}

Stereo TubeSaturation::process(Stereo samples) noexcept
{
    const auto gain = drive.next();
    const auto operatingPoint = bias.next();
    const auto depth = sag.next();
    const auto idle = plateCurrent(operatingPoint);
    auto output = oversampler.process(samples, [&](Stereo input)
    {
        for (std::size_t i = 0; i < input.size(); ++i)
        {
            auto& channel = channels[i];
            const auto coupled = input[i] - channel.inputCoupling.process(input[i], inputCoefficient);
            const auto current = plateCurrent(operatingPoint + gain * coupled);
            const auto draw = std::clamp(0.7f * (current - idle), 0.0f, 1.0f);
            const auto speed = draw > channel.supplyLoad.value ? supplyAttack : supplyRecovery;
            const auto load = channel.supplyLoad.process(draw, speed);
            const auto rail = 1.8f / (1.0f + depth * load);
            input[i] = 1.55f * (plateSwing(current, rail) - plateSwing(idle, rail));
        }
        return input;
    });
    const auto colour = tone.next();
    const auto outputGain = level.next();
    for (std::size_t i = 0; i < output.size(); ++i)
    {
        auto& channel = channels[i];
        const auto filtered = channel.tone.process(output[i], colour);
        output[i] = (filtered - channel.outputCoupling.process(filtered, outputCoefficient)) * outputGain;
    }
    return output;
}
} // namespace cyfrin
