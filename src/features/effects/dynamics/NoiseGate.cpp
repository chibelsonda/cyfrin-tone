#include "features/effects/dynamics/NoiseGate.h"

#include <cmath>

namespace cyfrin
{
void NoiseGate::prepare(double sampleRate) noexcept
{
    *this = NoiseGate {};
    rate = sampleRate;
    gateAttack = timeCoefficient(1.4f, rate);
}

void NoiseGate::configure(const Values& values) noexcept
{
    gateThreshold = dbToGain(param(values, Param::gateThreshold));
    gateRelease = timeCoefficient(param(values, Param::gateRelease), rate);
}

Stereo NoiseGate::process(Stereo samples) noexcept
{
    const auto peak = std::max(std::abs(samples[0]), std::abs(samples[1]));
    gateEnvelope = keepNormal(gateEnvelope + (peak > gateEnvelope ? gateAttack : gateRelease) * (peak - gateEnvelope));
    const auto position = std::clamp((gateEnvelope / gateThreshold - 0.50f) * 1.6f, 0.0f, 1.0f);
    const auto target = position * position * (3 - 2 * position);
    gateGain = keepNormal(gateGain + (target > gateGain ? gateAttack : gateRelease) * (target - gateGain));
    return { samples[0] * gateGain, samples[1] * gateGain };
}
} // namespace cyfrin
