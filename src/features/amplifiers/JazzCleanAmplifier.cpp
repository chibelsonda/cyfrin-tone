#include "features/amplifiers/JazzCleanAmplifier.h"

namespace cyfrin
{
void JazzCleanAmplifier::prepare(double rate, OversamplingMode mode) noexcept
{
    reset();
    oversampling.prepare(rate, mode);
    const auto innerRate = rate * oversamplingFactor(mode);
    couplingCorner = lowpassCoefficient(32.0f, innerRate);
    bandwidthCorner = lowpassCoefficient(9400.0f, innerRate);
    bassCorner = lowpassCoefficient(145.0f, innerRate);
    midBand = StateVariableFilter<float>::design(static_cast<float>(prewarpFrequency(innerRate, 690.0)), 1.12f);
    trebleCorner = lowpassCoefficient(2520.0f, innerRate);
    warmthCorner = lowpassCoefficient(630.0f, innerRate);
    supplyCorner = lowpassCoefficient(17.0f, innerRate);
    presenceCorner = lowpassCoefficient(4150.0f, innerRate);
    for (auto* control : { &gain, &pad, &bass, &middle, &treble, &warmth, &sag, &presence, &master })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void JazzCleanAmplifier::reset() noexcept
{
    channels = {};
    oversampling.reset();
}

void JazzCleanAmplifier::configure(const Values& values, bool immediate) noexcept
{
    const auto drive = 0.01f * param(values, Param::ampGain);
    update(gain, 1.02f + 2.1f * drive * drive, immediate);
    update(pad, param(values, Param::ampPad) >= 0.5f ? dbToGain(-6.0f) : 1.0f, immediate);
    update(bass, dbToGain(param(values, Param::ampBass)) - 1.0f, immediate);
    update(middle, midBand.k * (dbToGain(param(values, Param::ampMiddle)) - 1.0f), immediate);
    update(treble, dbToGain(param(values, Param::ampTreble)) - 1.0f, immediate);
    update(warmth, 0.01f * param(values, Param::ampWarmth), immediate);
    update(sag, 0.006f * param(values, Param::ampSag), immediate);
    update(presence, dbToGain(param(values, Param::ampPresence)) - 1.0f, immediate);
    update(master, dbToGain(param(values, Param::ampMaster)), immediate);
}

Stereo JazzCleanAmplifier::process(Stereo input) noexcept
{
    const auto inputGain = gain.next() * pad.next();
    const auto bassGain = bass.next(), midGain = middle.next(), trebleGain = treble.next();
    const auto warmthAmount = warmth.next(), sagAmount = sag.next(), presenceGain = presence.next();
    return oversampling.process(input, master.next(), [=, this](std::size_t channel, float sample)
    {
        auto& state = channels[channel];
        const auto ac = sample - state.coupling.process(sample, couplingCorner);
        constexpr auto preampRail = 2.8f;
        const auto preamp = preampRail * saturate(inputGain * ac / preampRail);
        const auto filtered = state.bandwidth.process(preamp, bandwidthCorner);

        const auto low = state.bass.process(filtered, bassCorner);
        const auto mids = state.middle.process(filtered, midBand).band;
        const auto high = filtered - state.treble.process(filtered, trebleCorner);
        const auto tone = filtered + bassGain * low + midGain * mids + trebleGain * high;
        const auto body = state.warmth.process(tone, warmthCorner);
        const auto voiced = tone + warmthAmount * (0.42f * body - 0.29f * (tone - body));

        const auto supply = 1.0f + sagAmount * state.supply.process(std::abs(voiced), supplyCorner);
        constexpr auto outputRail = 1.8f;
        const auto power = outputRail * saturate(voiced / (outputRail * supply));
        const auto base = state.presence.process(power, presenceCorner);
        return power + presenceGain * (power - base);
    });
}
} // namespace cyfrin
