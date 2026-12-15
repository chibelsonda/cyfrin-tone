#include "features/effects/dynamics/SoftGate.h"

namespace cyfrin
{
void SoftGate::prepare(double sampleRate) noexcept
{
    *this = SoftGate {};
    rate = sampleRate;
    detector.prepare(rate);
    detector.configure(0.65f, 18.0f);
    for (auto* control : { &threshold, &ratio, &knee, &range, &hysteresis })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void SoftGate::configure(const Values& values, bool immediate) noexcept
{
    update(threshold, param(values, Param::softGateThreshold), immediate);
    update(ratio, 3.25f - 0.0225f * param(values, Param::softGateSoftness), immediate);
    update(knee, param(values, Param::softGateKnee), immediate);
    update(range, param(values, Param::softGateRange), immediate);
    update(hysteresis, param(values, Param::softGateHysteresis), immediate);
    attack = timeCoefficient(param(values, Param::softGateAttack), rate);
    release = timeCoefficient(param(values, Param::softGateRelease), rate);
    holdSamples = static_cast<unsigned>(std::lround(0.001 * rate * param(values, Param::softGateHold)));
}

Stereo SoftGate::process(Stereo input) noexcept
{
    levelDb = detectorLevelDb(detector.process(input));
    const auto opening = threshold.next();
    const auto closing = opening - hysteresis.next();
    const auto ratioValue = ratio.next();
    const auto kneeWidth = knee.next();
    const auto depth = range.next();
    const auto active = hold.update(levelDb >= opening, levelDb < closing, holdSamples);
    // Hysteresis and hold keep a decaying note open. After it closes, the knee
    // smooths the transition to bounded downward expansion.
    const auto reduction = active ? 0.0f : expansionReduction(closing - levelDb, ratioValue, kneeWidth, depth);
    const auto scale = gain.process(dbToGain(-reduction), attack, release);
    return { input[0] * scale, input[1] * scale };
}

GateReadings SoftGate::readings() const noexcept
{
    return { levelDb, threshold.current, threshold.current - hysteresis.current, gain.reductionDb(), -180.0f, hold.active() };
}
} // namespace cyfrin
