#include "features/amplifiers/BassAmplifier.h"

namespace cyfrin
{
void BassAmplifier::prepare(double rate, OversamplingMode mode) noexcept
{
    reset();
    oversampling.prepare(rate, mode, 7.0f);
    const auto innerRate = rate * oversamplingFactor(mode);
    couplingCorner = lowpassCoefficient(24.0f, innerRate);
    driveInputCorner = lowpassCoefficient(195.0f, innerRate);
    driveOutputCorner = lowpassCoefficient(185.0f, innerRate);
    driveToneCorner = lowpassCoefficient(3720.0f, innerRate);
    bassCorner = lowpassCoefficient(118.0f, innerRate);
    midBand = StateVariableFilter<float>::design(static_cast<float>(prewarpFrequency(innerRate, 550.0)), 1.10f);
    trebleCorner = lowpassCoefficient(1830.0f, innerRate);
    presenceCorner = lowpassCoefficient(3050.0f, innerRate);
    supplyAttack = timeCoefficient(8.0f, innerRate);
    supplyRelease = timeCoefficient(110.0f, innerRate);
    deepBand = StateVariableFilter<float>::design(static_cast<float>(prewarpFrequency(innerRate, 47.0)), 0.94f);
    for (auto* control : { &inputGain, &driveGain, &blend, &bass, &middle, &treble, &presence, &sag, &master, &deep })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void BassAmplifier::reset() noexcept
{
    channels = {};
    oversampling.reset();
}

void BassAmplifier::configure(const Values& values, bool immediate) noexcept
{
    const auto drive = 0.01f * param(values, Param::ampGain);
    update(inputGain, 0.94f + 2.4f * drive * drive, immediate);
    update(driveGain, 2.15f + 4.0f * drive * drive, immediate);
    update(blend, 0.0062f * param(values, Param::ampDriveBlend), immediate);
    update(bass, dbToGain(param(values, Param::ampBass)) - 1.0f, immediate);
    update(middle, midBand.k * (dbToGain(param(values, Param::ampMiddle)) - 1.0f), immediate);
    update(treble, dbToGain(param(values, Param::ampTreble)) - 1.0f, immediate);
    update(presence, dbToGain(param(values, Param::ampPresence)) - 1.0f, immediate);
    update(sag, 0.009f * param(values, Param::ampSag), immediate);
    update(master, dbToGain(param(values, Param::ampMaster)), immediate);
    update(deep, param(values, Param::ampDeep) >= 0.5f ? 0.56f * deepBand.k : 0.0f, immediate);
}

Stereo BassAmplifier::process(Stereo input) noexcept
{
    const auto gain = inputGain.next(), overdrive = driveGain.next(), blendAmount = blend.next();
    const auto bassGain = bass.next(), midGain = middle.next(), trebleGain = treble.next();
    const auto presenceGain = presence.next(), sagAmount = sag.next(), deepAmount = deep.next();
    return oversampling.process(input, master.next(), [=, this](std::size_t channel, float sample)
    {
        auto& state = channels[channel];
        const auto coupled = sample - state.coupling.process(sample, couplingCorner);
        constexpr auto preampRail = 3.0f;
        const auto clean = preampRail * saturate(gain * coupled / preampRail);

        // Filter only the parallel drive path so the clean fundamental is always present.
        const auto highs = clean - state.driveInput.process(clean, driveInputCorner);
        constexpr auto driveBias = -0.26f;
        const auto dirty = saturate(overdrive * highs + driveBias) - saturate(driveBias);
        const auto ac = dirty - state.driveCoupling.process(dirty, driveOutputCorner);
        const auto combined = clean + blendAmount * state.driveTone.process(ac, driveToneCorner);

        const auto low = state.bass.process(combined, bassCorner);
        const auto mids = state.middle.process(combined, midBand).band;
        const auto high = combined - state.treble.process(combined, trebleCorner);
        const auto tone = combined + bassGain * low + midGain * mids + trebleGain * high;
        const auto load = std::abs(tone);
        const auto envelope = state.supply.process(load, load > state.supply.value ? supplyAttack : supplyRelease);
        const auto supply = 1.0f + sagAmount * envelope;
        constexpr auto powerRail = 1.75f;
        const auto power = powerRail * saturate(tone / (powerRail * supply));
        const auto voiced = power + presenceGain * (power - state.presence.process(power, presenceCorner));
        return voiced + deepAmount * state.deep.process(voiced, deepBand).band;
    });
}
} // namespace cyfrin
