#include "features/effects/filters/EnvelopeFilter.h"

#include <cmath>

namespace cyfrin
{
void EnvelopeFilter::prepare(double rate) noexcept
{
    stage.reset();
    envelope.prepare(rate);
    for (std::size_t i = 0; i < warpedCutoffs.size(); ++i)
        warpedCutoffs[i] = prewarpFrequency(rate, minimumHz * std::exp2(static_cast<double>(i) / pointsPerOctave));
    for (auto* control : { &centreOctave, &depth, &damping, &sensitivity, &low, &band })
        setSpeed(*control, 14.0f, rate);
    setSpeed(sweep, 8.0f, rate);
    sweep.setImmediate(0.0f);
    configure(defaults(), true);
    currentOctave = centreOctave.current;
}

void EnvelopeFilter::configure(const Values& values, bool immediate) noexcept
{
    const auto frequency = param(values, Param::envelopeFilterCutoff);
    if (immediate || frequency != previousCutoff)
    {
        previousCutoff = frequency;
        update(centreOctave, std::log2(frequency / minimumHz), immediate);
    }

    envelope.configure(param(values, Param::envelopeFilterAttack), param(values, Param::envelopeFilterRelease));
    update(sensitivity, envelopeSensitivityGain(param(values, Param::envelopeFilterSensitivity)), immediate);
    update(depth, param(values, Param::envelopeFilterDepth) * 0.03f, immediate);
    update(damping, 1.0f / param(values, Param::envelopeFilterResonance), immediate);
    const auto mode = resonantMode(param(values, Param::envelopeFilterMode));
    update(low, mode == ResonantMode::lowPass ? 1.0f : 0.0f, immediate);
    update(band, mode == ResonantMode::bandPass ? 1.0f : 0.0f, immediate);
}

float EnvelopeFilter::cutoff() const noexcept
{
    return minimumHz * std::exp2(currentOctave);
}

Stereo EnvelopeFilter::process(Stereo input) noexcept
{
    sweep.target = std::min(1.0f, envelope.process(input) * sensitivity.next());
    currentOctave = std::clamp(centreOctave.next() + depth.next() * sweep.next(), 0.0f, static_cast<float>(octaveSpan));
    const auto position = currentOctave * pointsPerOctave;
    const auto i = std::min(static_cast<std::size_t>(position), warpedCutoffs.size() - 2);
    const auto warped = std::lerp(warpedCutoffs[i], warpedCutoffs[i + 1], position - static_cast<float>(i));
    const auto k = static_cast<double>(damping.next());
    const auto lowMix = static_cast<double>(low.next());
    const auto bandMix = static_cast<double>(band.next());
    const auto highMix = std::max(0.0, 1.0 - lowMix - bandMix);
    return stage.process(input, warped, k, { lowMix, bandMix, highMix });
}
} // namespace cyfrin
