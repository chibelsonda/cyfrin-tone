#include "features/effects/drive/BluesOverdrive.h"

#include <cmath>

namespace cyfrin
{
namespace
{
constexpr float bias = 0.22f;
const float biasMagnitude = std::sqrt(1.0f + bias * bias);
constexpr float recoveryDepth = 0.9f;
} // namespace

void BluesOverdrive::prepare(double rate) noexcept
{
    channels = {};
    for (auto& channel : channels)
    {
        channel.previousInput = bias;
        channel.previousMagnitude = biasMagnitude;
    }
    sampleRate = rate;
    couplingCoefficient = lowpassCoefficient(46.0f, rate);
    bodyCoefficient = lowpassCoefficient(350.0f, rate);
    dcCoefficient = lowpassCoefficient(17.0f, rate);
    attack = timeCoefficient(2.6f, rate);
    release = timeCoefficient(85.0f, rate);
    for (auto* control : { &drive, &body, &tone, &level })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void BluesOverdrive::configure(const Values& values, bool immediate) noexcept
{
    update(drive, dbToGain(6.0f + param(values, Param::bluesGain) * 0.22f), immediate);
    update(body, dbToGain(-11.0f + param(values, Param::bluesBody) * 0.15f) - 1.0f, immediate);
    update(tone, lowpassCoefficient(1500.0f + param(values, Param::bluesTone) * 55.0f, sampleRate), immediate);
    update(level, dbToGain(param(values, Param::bluesLevel)), immediate);
}

Stereo BluesOverdrive::process(Stereo samples) noexcept
{
    const auto boost = drive.next();
    const auto bassShelf = body.next();
    const auto toneCoefficient = tone.next();
    const auto output = level.next();
    for (std::size_t i = 0; i < samples.size(); ++i)
    {
        auto& channel = channels[i];
        const auto coupled = samples[i] - channel.coupling.process(samples[i], couplingCoefficient);
        const auto driven = boost * (coupled + bassShelf * channel.body.process(coupled, bodyCoefficient));
        const auto peak = std::abs(driven);
        const auto envelope = channel.envelope.process(peak, peak > channel.envelope.value ? attack : release);
        const auto biased = bias + driven / (1.0f + recoveryDepth * envelope);
        const auto magnitude = std::sqrt(1.0f + biased * biased);
        // Rationalize the divided difference of sqrt(1 + x*x) to avoid cancellation.
        const auto clipped = (biased + channel.previousInput) / (magnitude + channel.previousMagnitude) - bias / biasMagnitude;
        channel.previousInput = biased;
        channel.previousMagnitude = magnitude;
        const auto ac = clipped - channel.dc.process(clipped, dcCoefficient);
        samples[i] = output * channel.tone.process(ac, toneCoefficient);
    }
    return samples;
}
} // namespace cyfrin
