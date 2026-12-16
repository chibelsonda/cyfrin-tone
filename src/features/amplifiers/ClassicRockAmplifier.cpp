#include "features/amplifiers/ClassicRockAmplifier.h"

namespace cyfrin
{
void ClassicRockAmplifier::prepare(double rate, OversamplingMode mode) noexcept
{
    reset();
    oversampling.prepare(rate, mode);
    const auto innerRate = rate * oversamplingFactor(mode);
    couplingCorner = lowpassCoefficient(67.0f, innerRate);
    leadCorner = lowpassCoefficient(210.0f, innerRate);
    interstageCorner = lowpassCoefficient(102.0f, innerRate);
    driverCorner = lowpassCoefficient(6400.0f, innerRate);
    bassCorner = lowpassCoefficient(233.0f, innerRate);
    trebleCorner = lowpassCoefficient(1810.0f, innerRate);
    supplyCorner = lowpassCoefficient(14.5f, innerRate);
    feedbackCorner = lowpassCoefficient(395.0f, innerRate);
    presenceCorner = lowpassCoefficient(3540.0f, innerRate);
    for (auto* control : { &gain, &bass, &middle, &treble, &presence, &sag, &master, &damping, &lead })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void ClassicRockAmplifier::reset() noexcept
{
    channels = {};
    oversampling.reset();
}

void ClassicRockAmplifier::configure(const Values& values, bool immediate) noexcept
{
    const auto drive = param(values, Param::ampGain) * 0.01f;
    update(gain, 1.15f + 6.9f * drive * drive, immediate);
    update(bass, 0.82f * dbToGain(param(values, Param::ampBass)), immediate);
    update(middle, 1.14f * dbToGain(param(values, Param::ampMiddle)), immediate);
    update(treble, 0.89f * dbToGain(param(values, Param::ampTreble)), immediate);
    update(presence, 0.91f * dbToGain(param(values, Param::ampPresence)), immediate);
    update(sag, 0.015f * param(values, Param::ampSag), immediate);
    update(master, dbToGain(param(values, Param::ampMaster)), immediate);
    update(damping, 0.0076f * param(values, Param::ampDamping), immediate);
    update(lead, param(values, Param::ampLead) >= 0.5f ? 1.0f : 0.0f, immediate);
}

Stereo ClassicRockAmplifier::process(Stereo input) noexcept
{
    const auto leadAmount = lead.next();
    const auto inputGain = gain.next() * (1.0f + 0.44f * leadAmount);
    const auto driverGain = 1.04f + 0.58f * leadAmount;
    const auto bassGain = bass.next(), midGain = middle.next(), trebleGain = treble.next();
    const auto presenceGain = presence.next(), sagAmount = sag.next(), negativeFeedback = damping.next();
    return oversampling.process(input, master.next(), [=, this](std::size_t channel, float sample)
    {
        auto& state = channels[channel];
        const auto coupled = sample - state.coupling.process(sample, couplingCorner);
        const auto focused = coupled - 0.72f * leadAmount * state.leadShelf.process(coupled, leadCorner);
        const auto preamp = saturate(inputGain * focused);
        const auto ac = preamp - state.interstage.process(preamp, interstageCorner);
        constexpr auto driverBias = -0.36f;
        const auto driver = saturate(driverGain * state.driverTone.process(ac, driverCorner) + driverBias) - saturate(driverBias);
        const auto low = state.bass.process(driver, bassCorner);
        const auto high = driver - state.treble.process(driver, trebleCorner);
        const auto tone = bassGain * low + midGain * (driver - low - high) + trebleGain * high;
        const auto supply = 1.0f + sagAmount * state.supply.process(std::abs(tone), supplyCorner);
        const auto powerInput = 1.18f * tone / supply - negativeFeedback * state.feedback.value;
        constexpr auto powerBias = 0.12f;
        const auto power = saturate(powerInput + powerBias) - saturate(powerBias);
        // The low-band feedback returns to the power-stage input on the next oversampled step.
        state.feedback.process(power, feedbackCorner);
        const auto warm = state.presence.process(power, presenceCorner);
        return warm + presenceGain * (power - warm);
    });
}
} // namespace cyfrin
