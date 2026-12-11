#include "features/effects/filters/AutoWah.h"

namespace cyfrin
{
void AutoWah::prepare(double sampleRate) noexcept
{
    envelope.prepare(sampleRate);
    for (std::size_t i = 0; i < warpedCentres.size(); ++i)
        warpedCentres[i] = WahResponse::design(sampleRate, 100.0f * static_cast<float>(i)
                                                   / static_cast<float>(warpedCentres.size() - 1)).warpedCentre;
    resonator.reset();
    setSpeed(sensitivity, 14.0f, sampleRate);
    setSpeed(range, 14.0f, sampleRate);
    setSpeed(sweep, 8.0f, sampleRate);
    sweep.setImmediate(0.0f);
    configure(defaults(), true);
}

void AutoWah::configure(const Values& values, bool immediate) noexcept
{
    envelope.configure(param(values, Param::autoWahAttack), param(values, Param::autoWahRelease));
    update(sensitivity, envelopeSensitivityGain(param(values, Param::autoWahSensitivity)), immediate);
    update(range, param(values, Param::autoWahRange) * 0.01f, immediate);
}

Stereo AutoWah::process(Stereo input) noexcept
{
    sweep.target = std::min(1.0f, envelope.process(input) * sensitivity.next()) * range.next();
    const auto index = sweep.next() * static_cast<float>(warpedCentres.size() - 1);
    const auto cell = std::min(static_cast<std::size_t>(index), warpedCentres.size() - 2);
    const auto centre = std::lerp(warpedCentres[cell], warpedCentres[cell + 1], index - static_cast<float>(cell));
    return resonator.process(input, centre);
}
} // namespace cyfrin
