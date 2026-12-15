#include "features/recorder/ProjectMasterLimiter.h"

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
    if (protection == settings)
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
} // namespace cyfrin
