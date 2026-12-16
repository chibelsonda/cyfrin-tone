#include "features/amplifiers/VintageCleanAmplifier.h"

namespace cyfrin
{
void VintageCleanAmplifier::prepare(double rate, OversamplingMode mode) noexcept
{
    channels = {};
    oversampling.prepare(rate, mode);
    const auto innerRate = rate * oversamplingFactor(mode);
    couplingCoefficient = lowpassCoefficient(38.0f, innerRate);
    bassCoefficient = lowpassCoefficient(178.0f, innerRate);
    trebleCoefficient = lowpassCoefficient(2670.0f, innerRate);
    supplyCoefficient = lowpassCoefficient(8.5f, innerRate);
    presenceCoefficient = lowpassCoefficient(4800.0f, innerRate);
    for (auto* control : { &gain, &bass, &middle, &treble, &presence, &sag, &master, &headroom })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void VintageCleanAmplifier::configure(const Values& values, bool immediate) noexcept
{
    const auto drive = param(values, Param::ampGain) * 0.01f;
    update(gain, 0.88f + 2.2f * drive * drive, immediate);
    update(bass, 0.97f * dbToGain(param(values, Param::ampBass)), immediate);
    update(middle, 0.70f * dbToGain(param(values, Param::ampMiddle)), immediate);
    update(treble, 1.10f * dbToGain(param(values, Param::ampTreble)), immediate);
    update(presence, dbToGain(param(values, Param::ampPresence)), immediate);
    update(sag, 0.013f * param(values, Param::ampSag), immediate);
    update(master, dbToGain(param(values, Param::ampMaster)), immediate);
    update(headroom, 1.0f + 0.009f * (param(values, Param::ampHeadroom) - 50.0f), immediate);
}

Stereo VintageCleanAmplifier::process(Stereo input) noexcept
{
    const auto drive = gain.next();
    const auto bassGain = bass.next(), midGain = middle.next(), trebleGain = treble.next();
    const auto presenceGain = presence.next(), sagAmount = sag.next();
    const auto supplyHeadroom = headroom.next();
    return oversampling.process(input, master.next(), [=, this](std::size_t channel, float sample)
    {
        auto& state = channels[channel];
        const auto coupled = sample - state.coupling.process(sample, couplingCoefficient);
        constexpr float bias = 0.045f;
        const auto pre = saturate(drive * coupled + bias) - saturate(bias);
        const auto low = state.bass.process(pre, bassCoefficient);
        const auto upper = pre - state.treble.process(pre, trebleCoefficient);
        const auto mid = pre - low - upper;
        const auto shaped = low * bassGain + mid * midGain + upper * trebleGain;
        const auto supply = 1.0f + sagAmount * state.supply.process(std::abs(shaped), supplyCoefficient);
        const auto power = 1.28f * (supplyHeadroom * saturate(0.78f * shaped / (supply * supplyHeadroom)));
        const auto warm = state.presence.process(power, presenceCoefficient);
        return warm + presenceGain * (power - warm);
    });
}
} // namespace cyfrin
