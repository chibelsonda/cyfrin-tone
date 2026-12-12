#include "features/effects/dynamics/FetCompressor.h"

#include <algorithm>
#include <cmath>

namespace cyfrin
{
namespace
{
float attenuate(float input, float gain) noexcept
{
    // The FET shunt conducts slightly more at higher drain voltage.
    const auto voltageSquared = input * input;
    const auto conductance = 0.14f * (1.0f - gain) * (voltageSquared / (1.0f + voltageSquared));
    return input * gain / (1.0f + conductance);
}
} // namespace

void FetCompressor::prepare(double rate) noexcept
{
    *this = FetCompressor {};
    sampleRate = rate;
    for (auto* control : { &threshold, &ratio, &attack, &release, &mix, &makeup })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void FetCompressor::configure(const Values& values, bool immediate) noexcept
{
    update(threshold, param(values, Param::fetThreshold), immediate);
    update(ratio, param(values, Param::fetRatio), immediate);
    update(attack, timeCoefficient(param(values, Param::fetAttack), sampleRate), immediate);
    update(release, timeCoefficient(param(values, Param::fetRelease), sampleRate), immediate);
    update(mix, 0.01f * param(values, Param::fetMix), immediate);
    update(makeup, dbToGain(param(values, Param::fetMakeup)), immediate);
}

Stereo FetCompressor::process(Stereo samples) noexcept
{
    const auto peak = std::max(std::abs(samples[0]), std::abs(samples[1]));
    const auto feedback = attenuate(peak, cellGain);
    const auto aboveThreshold = 20.0f * std::log10(std::max(feedback, 1.0e-9f)) - threshold.next();
    const auto compressionRatio = ratio.next();
    const auto target = (compressionRatio - 1.0f) * softKneeOverage(aboveThreshold, 2.0f);
    // Compensate for feedback loop gain so the fastest attack stays stable at high ratios.
    const auto attackCoefficient = attack.next() / compressionRatio;
    const auto releaseCoefficient = release.next();
    const auto coefficient = target > reductionDb ? attackCoefficient : releaseCoefficient;
    reductionDb = keepNormal(std::clamp(reductionDb + coefficient * (target - reductionDb), 0.0f, 48.0f));
    cellGain = dbToGain(-reductionDb);

    const auto blend = mix.next();
    const auto level = makeup.next();
    for (auto& sample : samples)
        sample = std::lerp(sample, attenuate(sample, cellGain), blend) * level;
    return samples;
}
} // namespace cyfrin
