#include "features/effects/dynamics/GuitarSustainer.h"

#include <algorithm>
#include <cmath>

namespace cyfrin
{
void GuitarSustainer::prepare(double rate) noexcept
{
    *this = GuitarSustainer {};
    sampleRate = rate;
    peakRelease = timeCoefficient(32.0f, rate);
    liftRelease = timeCoefficient(8.0f, rate);
    for (auto* control : { &sustain, &bloom, &floor, &level })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void GuitarSustainer::configure(const Values& values, bool immediate) noexcept
{
    update(sustain, 0.01f * param(values, Param::sustainAmount), immediate);
    update(bloom, timeCoefficient(param(values, Param::sustainBloom), sampleRate), immediate);
    update(floor, param(values, Param::sustainFloor), immediate);
    update(level, dbToGain(param(values, Param::sustainLevel)), immediate);
}

Stereo GuitarSustainer::process(Stereo samples) noexcept
{
    const auto peak = std::max(std::abs(samples[0]), std::abs(samples[1]));
    const auto heldPeak = envelope.process(peak, peak > envelope.value ? 1.0f : peakRelease);
    const auto detectedDb = 20.0f * std::log10(std::max(heldPeak, 1.0e-9f));
    const auto headroom = std::clamp(-20.0f - detectedDb, 0.0f, 22.0f);
    const auto position = std::clamp((detectedDb - floor.next()) / 18.0f, 0.0f, 1.0f);
    const auto aboveFloor = position * position * (3.0f - 2.0f * position);
    const auto target = sustain.next() * headroom * aboveFloor;
    const auto rise = bloom.next();
    // An incoming pick can remove the remaining lift immediately.
    const auto smoothed = lift.process(target, target > lift.value ? rise : liftRelease);
    boostDb = std::min(headroom, smoothed);

    const auto gain = dbToGain(boostDb) * level.next();
    return { samples[0] * gain, samples[1] * gain };
}
} // namespace cyfrin
