#include "features/effects/dynamics/AdaptiveGate.h"

namespace cyfrin
{
void AdaptiveGate::prepare(double sampleRate) noexcept
{
    *this = AdaptiveGate {};
    rate = sampleRate;
    detector.prepare(rate);
    detector.configure(0.6f, 14.0f);
    attack = timeCoefficient(2.0f, rate);
    estimation = timeCoefficient(80.0f, rate);
    learning = timeCoefficient(420.0f, rate);
    transition = timeCoefficient(140.0f, rate);
    holdSamples = static_cast<unsigned>(0.085 * rate);
    configure(defaults(), true);
}

void AdaptiveGate::configure(const Values& values, bool immediate) noexcept
{
    lower = param(values, Param::adaptiveGateMinimum);
    upper = std::max(lower, param(values, Param::adaptiveGateMaximum));
    manual = param(values, Param::adaptiveGateThreshold);
    margin = param(values, Param::adaptiveGateMargin);
    sensitivityDb = 0.18f * (55.0f - param(values, Param::adaptiveGateSensitivity));
    hysteresis = param(values, Param::adaptiveGateHysteresis);
    reductionGain = dbToGain(-param(values, Param::adaptiveGateRange));
    release = timeCoefficient(param(values, Param::adaptiveGateRelease), rate);
    adaptation = timeCoefficient(7000.0f - 60.0f * param(values, Param::adaptiveGateSpeed), rate);
    mode = static_cast<unsigned>(std::lround(param(values, Param::adaptiveGateMode)));
    freeze = param(values, Param::adaptiveGateFreeze) >= 0.5f;
    if (immediate)
        threshold.value = mode == 0 ? manual : std::clamp(noise.estimate() + margin + sensitivityDb, lower, upper);
}

Stereo AdaptiveGate::process(Stereo input) noexcept
{
    const auto square = 0.5f * (input[0] * input[0] + input[1] * input[1]);
    const auto rmsDb = detectorLevelDb(std::sqrt(rms.process(square, estimation)));
    levelDb = detectorLevelDb(detector.process(input));
    const auto target = mode == 0 ? manual : std::clamp(noise.estimate() + margin + sensitivityDb, lower, upper);
    const auto opening = threshold.process(target, transition);
    const auto closing = opening - hysteresis;
    const auto open = hold.update(levelDb >= opening, levelDb < closing, holdSamples);
    // Use the detector's closing boundary as well as the hold state to exclude note tails.
    if (mode != 0)
        noise.process(rmsDb, mode == 2, freeze, !open && levelDb < closing, adaptation, learning);
    const auto scale = gain.process(open ? 1.0f : reductionGain, attack, release);
    return { input[0] * scale, input[1] * scale };
}

GateReadings AdaptiveGate::readings() const noexcept
{
    return { levelDb, threshold.value, threshold.value - hysteresis,
             gain.reductionDb(), noise.estimate(), hold.active() };
}
} // namespace cyfrin
