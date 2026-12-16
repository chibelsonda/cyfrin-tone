#include "features/amplifiers/ModernGainAmplifier.h"

namespace cyfrin
{
void ModernGainAmplifier::prepare(double rate, OversamplingMode mode) noexcept
{
    reset();
    oversampling.prepare(rate, mode);
    const auto innerRate = rate * oversamplingFactor(mode);
    inputCoupling = lowpassCoefficient(42.0f, innerRate);
    tightShelf = lowpassCoefficient(165.0f, innerRate);
    interstageCoupling = lowpassCoefficient(78.0f, innerRate);
    interstageTone = lowpassCoefficient(5300.0f, innerRate);
    bassCorner = lowpassCoefficient(220.0f, innerRate);
    trebleCorner = lowpassCoefficient(1580.0f, innerRate);
    supplyCorner = lowpassCoefficient(10.0f, innerRate);
    presenceCorner = lowpassCoefficient(3400.0f, innerRate);
    resonanceUpper = lowpassCoefficient(185.0f, innerRate);
    resonanceLower = lowpassCoefficient(62.0f, innerRate);
    for (auto* control : { &firstGain, &secondGain, &bass, &middle, &treble, &presence, &sag, &master, &resonance, &tight })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void ModernGainAmplifier::reset() noexcept
{
    channels = {};
    oversampling.reset();
}

void ModernGainAmplifier::configure(const Values& values, bool immediate) noexcept
{
    const auto drive = 0.01f * param(values, Param::ampGain);
    update(firstGain, 1.05f + 9.8f * drive * drive, immediate);
    update(secondGain, 1.1f + 4.6f * drive, immediate);
    update(bass, 0.88f * dbToGain(param(values, Param::ampBass)), immediate);
    update(middle, 0.72f * dbToGain(param(values, Param::ampMiddle)), immediate);
    update(treble, 0.84f * dbToGain(param(values, Param::ampTreble)), immediate);
    update(presence, dbToGain(param(values, Param::ampPresence)), immediate);
    update(sag, 0.013f * param(values, Param::ampSag), immediate);
    update(master, dbToGain(param(values, Param::ampMaster)), immediate);
    update(resonance, 2.0f * (dbToGain(param(values, Param::ampResonance)) - 1.0f), immediate);
    update(tight, param(values, Param::ampTight) >= 0.5f ? 0.68f : 0.0f, immediate);
}

Stereo ModernGainAmplifier::process(Stereo input) noexcept
{
    const auto inputGain = firstGain.next(), stageGain = secondGain.next();
    const auto bassGain = bass.next(), midGain = middle.next(), trebleGain = treble.next();
    const auto presenceGain = presence.next(), sagAmount = sag.next();
    const auto resonanceGain = resonance.next(), tightAmount = tight.next();
    return oversampling.process(input, master.next(), [=, this](std::size_t channel, float sample)
    {
        auto& state = channels[channel];
        const auto coupled = sample - state.inputCoupling.process(sample, inputCoupling);
        const auto focused = coupled - tightAmount * state.tightShelf.process(coupled, tightShelf);
        constexpr auto bias = -0.40f;
        const auto preamp = saturate(inputGain * focused + bias) - saturate(bias);
        const auto ac = preamp - state.interstageCoupling.process(preamp, interstageCoupling);
        const auto clipped = saturate(stageGain * state.interstageTone.process(ac, interstageTone));
        const auto low = state.bass.process(clipped, bassCorner);
        const auto high = clipped - state.treble.process(clipped, trebleCorner);
        const auto tone = bassGain * low + midGain * (clipped - low - high) + trebleGain * high;
        const auto supply = 1.0f + sagAmount * state.supply.process(std::abs(tone), supplyCorner);
        const auto power = saturate(1.22f * tone / supply);
        const auto warm = state.presence.process(power, presenceCorner);
        const auto thump = state.resonanceUpper.process(power, resonanceUpper)
                         - state.resonanceLower.process(power, resonanceLower);
        return warm + presenceGain * (power - warm) + resonanceGain * thump;
    });
}
} // namespace cyfrin
