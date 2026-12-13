#include "features/effects/dynamics/Swell.h"

namespace cyfrin
{
void Swell::prepare(double sampleRate) noexcept
{
    rate = sampleRate;
    fast.prepare(rate);
    fast.configure(0.35f, 9.0f);
    baseline.prepare(rate);
    baseline.configure(7.0f, 50.0f);
    setSpeed(mix, 10.0f, rate);
    fallStep = static_cast<float>(1.0 / (0.005 * rate));
    minimumRetriggerFrames = static_cast<unsigned>(0.045 * rate);
    rearmFrames = static_cast<unsigned>(0.014 * rate);
    configure(defaults(), true);
    reset();
}

void Swell::reset() noexcept
{
    fast.reset();
    baseline.reset();
    phase = 0.0;
    gain = 0.0f;
    framesUntilRetrigger = quietFrames = 0;
    active = previousTransient = false;
}

void Swell::configure(const Values& values, bool immediate) noexcept
{
    attackStep = 1000.0 / (static_cast<double>(param(values, Param::swellAttack)) * rate);
    threshold = dbToGain(param(values, Param::swellThreshold));
    update(mix, param(values, Param::swellMix) * 0.01f, immediate);
}

Stereo Swell::process(Stereo input, float enabled) noexcept
{
    const auto inputPeak = std::max(std::abs(input[0]), std::abs(input[1]));
    const auto peak = fast.processPeak(inputPeak);
    // Follow recent peaks so the ordinary peaks within a held chord do not count as new picks.
    const auto level = baseline.processPeak(peak);
    const auto transient = peak > 1.65f * std::max(level, threshold);
    quietFrames = inputPeak < 0.5f * threshold ? std::min(quietFrames + 1, rearmFrames) : 0;
    if (framesUntilRetrigger > 0)
        --framesUntilRetrigger;

    if (active && (quietFrames == rearmFrames || peak < 0.5f * threshold))
    {
        active = false;
        fast.reset();
        baseline.reset();
    }
    else if ((!active && peak >= threshold)
        || (active && transient && !previousTransient && framesUntilRetrigger == 0))
    {
        active = true;
        phase = 0.0;
        framesUntilRetrigger = minimumRetriggerFrames;
    }
    previousTransient = transient;

    // Hysteresis keeps the gate open between waveform peaks. Retriggering fades the existing gain down.
    const auto target = active ? static_cast<float>(phase * phase * (3.0 - 2.0 * phase)) : 0.0f;
    phase = std::min(1.0, phase + attackStep);
    gain = std::max(target, gain - fallStep);
    const auto amount = std::lerp(1.0f, gain, mix.next() * enabled);
    return { input[0] * amount, input[1] * amount };
}
} // namespace cyfrin
