#include "features/amplifiers/BoutiqueBluesAmplifier.h"

namespace cyfrin
{
void BoutiqueBluesAmplifier::prepare(double rate, OversamplingMode mode) noexcept
{
    reset();
    oversampling.prepare(rate, mode);
    const auto innerRate = rate * oversamplingFactor(mode);
    couplingCorner = lowpassCoefficient(52.0f, innerRate);
    fatLowCorner = lowpassCoefficient(160.0f, innerRate);
    fatHighCorner = lowpassCoefficient(930.0f, innerRate);
    biasAttack = timeCoefficient(11.0f, innerRate);
    biasRelease = timeCoefficient(105.0f, innerRate);
    interstageCorner = lowpassCoefficient(73.0f, innerRate);
    bassCorner = lowpassCoefficient(185.0f, innerRate);
    trebleCorner = lowpassCoefficient(2160.0f, innerRate);
    supplyCorner = lowpassCoefficient(7.6f, innerRate);
    presenceCorner = lowpassCoefficient(3250.0f, innerRate);
    for (auto* control : { &gain, &bass, &middle, &treble, &presence, &sag, &master, &bloom, &fat })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void BoutiqueBluesAmplifier::reset() noexcept
{
    channels = {};
    oversampling.reset();
}

void BoutiqueBluesAmplifier::configure(const Values& values, bool immediate) noexcept
{
    const auto drive = 0.01f * param(values, Param::ampGain);
    update(gain, 1.05f + 5.6f * drive * drive, immediate);
    update(bass, 0.94f * dbToGain(param(values, Param::ampBass)), immediate);
    update(middle, 1.06f * dbToGain(param(values, Param::ampMiddle)), immediate);
    update(treble, 0.86f * dbToGain(param(values, Param::ampTreble)), immediate);
    update(presence, 0.83f * dbToGain(param(values, Param::ampPresence)), immediate);
    update(sag, 0.016f * param(values, Param::ampSag), immediate);
    update(master, dbToGain(param(values, Param::ampMaster)), immediate);
    update(bloom, 0.0062f * param(values, Param::ampBloom), immediate);
    update(fat, param(values, Param::ampFat) >= 0.5f ? 1.0f : 0.0f, immediate);
}

Stereo BoutiqueBluesAmplifier::process(Stereo input) noexcept
{
    const auto inputGain = gain.next(), bloomDepth = bloom.next(), fatAmount = fat.next();
    const auto bassGain = bass.next(), midGain = middle.next(), trebleGain = treble.next();
    const auto presenceGain = presence.next(), sagAmount = sag.next();
    return oversampling.process(input, master.next(), [=, this](std::size_t channel, float sample)
    {
        auto& state = channels[channel];
        const auto coupled = sample - state.coupling.process(sample, couplingCorner);
        const auto body = state.fatHigh.process(coupled, fatHighCorner);
        const auto lowMids = body - state.fatLow.process(body, fatLowCorner);
        const auto driven = inputGain * (coupled + 0.92f * fatAmount * lowMids);

        // Approximate cathode bias shifting under sustained drive and recovering between notes.
        const auto current = std::max(0.0f, std::abs(driven) - 0.075f);
        const auto charge = state.biasCharge.process(current, current > state.biasCharge.value ? biasAttack : biasRelease);
        const auto bias = 0.055f + bloomDepth * charge / (0.30f + charge);
        const auto pre = saturate(driven + bias) - saturate(bias);
        const auto ac = pre - state.interstage.process(pre, interstageCorner);
        const auto low = state.bass.process(ac, bassCorner);
        const auto high = ac - state.treble.process(ac, trebleCorner);
        const auto tone = bassGain * low + midGain * (ac - low - high) + trebleGain * high;
        const auto supply = 1.0f + sagAmount * state.supply.process(std::abs(tone), supplyCorner);
        const auto power = saturate(1.15f * tone / supply);
        const auto warm = state.presence.process(power, presenceCorner);
        return warm + presenceGain * (power - warm);
    });
}
} // namespace cyfrin
