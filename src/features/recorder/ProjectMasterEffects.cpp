#include "features/recorder/ProjectMasterEffects.h"

#include <cmath>

namespace cyfrin
{
namespace
{
constexpr float releaseMs = 80.0f;
}

void ProjectMasterLimiter::prepare(double sampleRate, const ProjectMasterProtection& protection) noexcept
{
    limiter.prepare(sampleRate);
    limiter.configure(0.0f, protection.ceilingDb, releaseMs, true);
    protectedMix.reset(sampleRate, 0.010);
    protectedMix.setCurrentAndTargetValue(protection.enabled ? 1.0f : 0.0f);
    settings = protection;
}

void ProjectMasterLimiter::setProtection(const ProjectMasterProtection& protection) noexcept
{
    if (protection.enabled == settings.enabled && protection.ceilingDb == settings.ceilingDb)
        return;

    if (protection.enabled)
    {
        if (protectedMix.getCurrentValue() == 0.0f)
            limiter.reset();
        limiter.configure(0.0f, protection.ceilingDb, releaseMs, true);
        // A fade into protection would expose peaks above the ceiling during the fade.
        protectedMix.setCurrentAndTargetValue(1.0f);
    }
    else
        protectedMix.setTargetValue(0.0f);

    settings = protection;
}

Stereo ProjectMasterLimiter::process(Stereo input) noexcept
{
    const auto wet = protectedMix.getNextValue();
    if (wet == 0.0f)
        return input;

    for (auto& sample : input)
        if (!std::isfinite(sample))
            sample = 0.0f;

    const auto limited = limiter.process(input);
    if (wet == 1.0f)
        return limited;
    return { std::lerp(input[0], limited[0], wet), std::lerp(input[1], limited[1], wet) };
}

float ProjectMasterLimiter::gainReductionDb() const noexcept
{
    return settings.enabled ? limiter.gainReduction() : 0.0f;
}

void ProjectMasterEffects::prepare(double sampleRate, const ProjectMasterProtection& initial) noexcept
{
    rate = sampleRate;
    lowCut.prepare(rate, initial.lowCutHz > 0.0f ? initial.lowCutHz : 20.0f, false);
    highCut.prepare(rate, initial.highCutHz > 0.0f ? initial.highCutHz : 20000.0f, false);
    lowCutWet.reset(rate, 0.010);
    highCutWet.reset(rate, 0.010);
    lowCutWet.setCurrentAndTargetValue(initial.lowCutHz > 0.0f ? 1.0f : 0.0f);
    highCutWet.setCurrentAndTargetValue(initial.highCutHz > 0.0f ? 1.0f : 0.0f);
    limiter.prepare(rate, initial);
    settings = initial;
}

void ProjectMasterEffects::setSettings(const ProjectMasterProtection& next) noexcept
{
    if (next == settings)
        return;
    const auto configure = [this](auto& filter, auto& wet, float frequency, float previous)
    {
        if (frequency == previous)
            return;
        if (frequency > 0.0f)
        {
            if (wet.getCurrentValue() == 0.0f)
                filter.prepare(rate, frequency, false);
            else
                filter.configure(frequency, false, false);
        }
        wet.setTargetValue(frequency > 0.0f ? 1.0f : 0.0f);
    };
    configure(lowCut, lowCutWet, next.lowCutHz, settings.lowCutHz);
    configure(highCut, highCutWet, next.highCutHz, settings.highCutHz);
    limiter.setProtection(next);
    settings = next;
}

bool ProjectMasterEffects::isProcessing() const noexcept
{
    return settings.lowCutHz > 0.0f || settings.highCutHz > 0.0f
        || lowCutWet.isSmoothing() || highCutWet.isSmoothing() || limiter.isProcessing();
}

Stereo ProjectMasterEffects::process(Stereo input) noexcept
{
    const auto apply = [](Stereo frame, auto& filter, auto& wet)
    {
        const auto blend = wet.getNextValue();
        if (blend == 0.0f)
            return frame;
        const auto filtered = filter.process(frame);
        return Stereo { std::lerp(frame[0], filtered[0], blend), std::lerp(frame[1], filtered[1], blend) };
    };
    return limiter.process(apply(apply(input, lowCut, lowCutWet), highCut, highCutWet));
}
} // namespace cyfrin
