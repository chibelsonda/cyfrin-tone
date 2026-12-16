#include "features/amplifiers/TweedAmplifier.h"

namespace cyfrin
{
void TweedAmplifier::prepare(double rate, OversamplingMode mode) noexcept
{
    reset();
    oversampling.prepare(rate, mode);
    const auto innerRate = rate * oversamplingFactor(mode);
    couplingCoefficient = lowpassCoefficient(53.0f, innerRate);
    bassCoefficient = lowpassCoefficient(198.0f, innerRate);
    trebleCoefficient = lowpassCoefficient(2060.0f, innerRate);
    supplyCoefficient = lowpassCoefficient(6.2f, innerRate);
    presenceCoefficient = lowpassCoefficient(3650.0f, innerRate);
    for (auto* control : { &gain, &bass, &middle, &treble, &presence, &sag, &master, &bias })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void TweedAmplifier::reset() noexcept
{
    channels = {};
    oversampling.reset();
}

void TweedAmplifier::configure(const Values& values, bool immediate) noexcept
{
    const auto drive = param(values, Param::ampGain) * 0.01f;
    update(gain, 1.06f + 4.3f * drive * drive, immediate);
    update(bass, 0.86f * dbToGain(param(values, Param::ampBass)), immediate);
    update(middle, 1.14f * dbToGain(param(values, Param::ampMiddle)), immediate);
    update(treble, 0.78f * dbToGain(param(values, Param::ampTreble)), immediate);
    update(presence, 0.78f * dbToGain(param(values, Param::ampPresence)), immediate);
    update(sag, 0.019f * param(values, Param::ampSag), immediate);
    update(master, dbToGain(param(values, Param::ampMaster)), immediate);
    update(bias, (param(values, Param::ampBias) - 50.0f) * 0.0054f, immediate);
}

Stereo TweedAmplifier::process(Stereo input) noexcept
{
    const auto drive = gain.next(), offset = bias.next();
    const auto bassGain = bass.next(), midGain = middle.next(), trebleGain = treble.next();
    const auto presenceGain = presence.next(), sagAmount = sag.next();
    return oversampling.process(input, master.next(), [=, this](std::size_t channel, float sample)
    {
        auto& state = channels[channel];
        const auto coupled = sample - state.coupling.process(sample, couplingCoefficient);
        const auto pre = saturate(drive * coupled + offset) - saturate(offset);
        const auto low = state.bass.process(pre, bassCoefficient);
        const auto high = pre - state.treble.process(pre, trebleCoefficient);
        const auto shaped = bassGain * low + midGain * (pre - low - high) + trebleGain * high;
        const auto supply = 1.0f + sagAmount * state.supply.process(std::abs(shaped), supplyCoefficient);
        const auto powerBias = 0.60f * offset;
        const auto power = saturate(1.13f * shaped / supply + powerBias) - saturate(powerBias);
        const auto warm = state.presence.process(power, presenceCoefficient);
        return warm + presenceGain * (power - warm);
    });
}
} // namespace cyfrin
