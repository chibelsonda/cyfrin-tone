#include "features/amplifiers/BoutiqueMelodicLeadAmplifier.h"

namespace cyfrin
{
void BoutiqueMelodicLeadAmplifier::prepare(double rate, OversamplingMode mode) noexcept
{
    reset();
    oversampling.prepare(rate, mode);
    const auto innerRate = rate * oversamplingFactor(mode);
    couplingCorner = lowpassCoefficient(67.0f, innerRate);
    envelopeAttack = timeCoefficient(6.0f, innerRate);
    envelopeRelease = timeCoefficient(145.0f, innerRate);
    interstageCorner = lowpassCoefficient(96.0f, innerRate);
    silkCorner = lowpassCoefficient(3370.0f, innerRate);
    bassCorner = lowpassCoefficient(205.0f, innerRate);
    trebleCorner = lowpassCoefficient(2110.0f, innerRate);
    supplyCorner = lowpassCoefficient(11.8f, innerRate);
    presenceCorner = lowpassCoefficient(3750.0f, innerRate);
    for (auto* control : { &gain, &bass, &middle, &treble, &presence, &sag, &master, &sustain, &silk })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void BoutiqueMelodicLeadAmplifier::reset() noexcept
{
    channels = {};
    oversampling.reset();
}

void BoutiqueMelodicLeadAmplifier::configure(const Values& values, bool immediate) noexcept
{
    const auto drive = 0.01f * param(values, Param::ampGain);
    update(gain, 1.15f + 7.2f * drive * drive, immediate);
    update(bass, 0.86f * dbToGain(param(values, Param::ampBass)), immediate);
    update(middle, 1.13f * dbToGain(param(values, Param::ampMiddle)), immediate);
    update(treble, 0.81f * dbToGain(param(values, Param::ampTreble)), immediate);
    update(presence, 0.87f * dbToGain(param(values, Param::ampPresence)), immediate);
    update(sag, 0.015f * param(values, Param::ampSag), immediate);
    update(master, dbToGain(param(values, Param::ampMaster)), immediate);
    update(sustain, 0.01f * param(values, Param::ampSustain), immediate);
    update(silk, param(values, Param::ampSilk) >= 0.5f ? 1.0f : 0.0f, immediate);
}

Stereo BoutiqueMelodicLeadAmplifier::process(Stereo input) noexcept
{
    const auto inputGain = gain.next(), sustainAmount = sustain.next(), silkBlend = 0.72f * silk.next();
    const auto bassGain = bass.next(), midGain = middle.next(), trebleGain = treble.next();
    const auto presenceGain = presence.next(), sagAmount = sag.next();
    const auto sustainMakeup = 1.0f + 1.12f * sustainAmount;
    return oversampling.process(input, master.next(), [=, this](std::size_t channel, float sample)
    {
        auto& state = channels[channel];
        const auto coupled = sample - state.coupling.process(sample, couplingCorner);
        const auto level = std::abs(coupled);
        const auto envelope = state.envelope.process(level, level > state.envelope.value ? envelopeAttack : envelopeRelease);
        const auto aboveThreshold = std::max(0.0f, envelope - 0.025f);
        const auto sustainGain = sustainMakeup / (1.0f + 6.3f * sustainAmount * aboveThreshold);

        constexpr auto firstBias = -0.20f, driverBias = 0.17f;
        const auto first = saturate(inputGain * sustainGain * coupled + firstBias) - saturate(firstBias);
        const auto ac = first - state.interstage.process(first, interstageCorner);
        const auto driverInput = std::lerp(ac, state.silk.process(ac, silkCorner), silkBlend);
        const auto driver = saturate(1.29f * driverInput + driverBias) - saturate(driverBias);
        const auto low = state.bass.process(driver, bassCorner);
        const auto high = driver - state.treble.process(driver, trebleCorner);
        const auto tone = bassGain * low + midGain * (driver - low - high) + trebleGain * high;
        const auto supply = 1.0f + sagAmount * state.supply.process(std::abs(tone), supplyCorner);
        const auto power = saturate(1.16f * tone / supply);
        const auto warm = state.presence.process(power, presenceCorner);
        return warm + presenceGain * (power - warm);
    });
}
} // namespace cyfrin
