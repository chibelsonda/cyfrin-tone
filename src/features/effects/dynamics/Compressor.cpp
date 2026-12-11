#include "features/effects/dynamics/Compressor.h"

#include <cmath>

namespace cyfrin
{
void Compressor::prepare(double sampleRate) noexcept
{
    *this = Compressor {};
    rate = sampleRate;
    setSpeed(compressorGain, 3, rate);
    compressorGain.setImmediate(1);
}

void Compressor::configure(const Values& values) noexcept
{
    compressorAttack = timeCoefficient(param(values, Param::compAttack), rate);
    compressorRelease = timeCoefficient(param(values, Param::compRelease), rate);
    thresholdDb = param(values, Param::compThreshold);
    ratio = 1 - 1 / param(values, Param::compRatio);
    makeup = dbToGain(param(values, Param::compMakeup));
}

Stereo Compressor::process(Stereo samples) noexcept
{
    const auto peak = std::max(std::abs(samples[0]), std::abs(samples[1]));
    const auto coefficient = peak > compressorEnvelope ? compressorAttack : compressorRelease;
    compressorEnvelope = keepNormal(compressorEnvelope + coefficient * (peak - compressorEnvelope));
    const auto above = 20.0f * std::log10(std::max(compressorEnvelope, 1.0e-9f)) - thresholdDb;
    constexpr float halfKnee = 4.0f;
    const auto knee = std::clamp(above + halfKnee, 0.0f, halfKnee * 2);
    const auto reduction = ratio * (knee * knee / (halfKnee * 4) + std::max(0.0f, above - halfKnee));
    compressorGain.target = makeup * dbToGain(-reduction);
    const auto appliedGain = compressorGain.next();
    return { samples[0] * appliedGain, samples[1] * appliedGain };
}
} // namespace cyfrin
