#include "features/effects/dynamics/Limiter.h"

#include <cmath>

namespace cyfrin
{
void Limiter::prepare(double sampleRate) noexcept
{
    rate = sampleRate;
    gain = 1.0f;
    for (auto* control : { &drive, &ceiling, &release })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void Limiter::configure(const Values& values, bool immediate) noexcept
{
    configure(param(values, Param::limiterDrive), param(values, Param::limiterCeiling),
              param(values, Param::limiterRelease), immediate);
}

void Limiter::configure(float driveDb, float ceilingDb, float releaseMs, bool immediate) noexcept
{
    update(drive, dbToGain(driveDb), immediate);
    update(ceiling, dbToGain(ceilingDb), immediate);
    update(release, timeCoefficient(releaseMs, rate), immediate);
}

Stereo Limiter::process(Stereo input) noexcept
{
    const auto inputGain = drive.next();
    const auto peak = std::max(std::abs(input[0]), std::abs(input[1])) * inputGain;
    const auto limit = ceiling.next();
    const auto allowedGain = peak > limit ? limit / peak : 1.0f;
    const auto recoveredGain = gain + release.next() * (1.0f - gain);

    // Apply both channels' peak constraint immediately and slew only the recovery.
    gain = std::min(recoveredGain, allowedGain);
    const auto appliedGain = inputGain * gain;
    return { input[0] * appliedGain, input[1] * appliedGain };
}

float Limiter::gainReduction() const noexcept
{
    return -20.0f * std::log10(std::max(gain, 1.0e-9f));
}
} // namespace cyfrin
