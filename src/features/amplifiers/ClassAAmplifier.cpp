#include "features/amplifiers/ClassAAmplifier.h"

#include <cmath>
#include <numbers>

namespace cyfrin
{
void ClassAAmplifier::prepare(double rate, OversamplingMode mode) noexcept
{
    reset();
    oversampling.prepare(rate, mode);
    const auto innerRate = rate * oversamplingFactor(mode);
    couplingCorner = lowpassCoefficient(59.0f, innerRate);
    chimeCorner = lowpassCoefficient(2450.0f, innerRate);
    bassCorner = lowpassCoefficient(184.0f, innerRate);
    trebleCorner = lowpassCoefficient(2540.0f, innerRate);
    supplyCorner = lowpassCoefficient(12.5f, innerRate);
    presenceCorner = lowpassCoefficient(3100.0f, innerRate);
    const auto portRatio = std::tan(std::numbers::pi * 1900.0 / innerRate);
    cutAdaptation = static_cast<float>(portRatio / (1.0 + portRatio));
    for (auto* control : { &gain, &bass, &middle, &treble, &presence, &sag, &master, &cut, &chime })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void ClassAAmplifier::reset() noexcept
{
    channels = {};
    oversampling.reset();
}

void ClassAAmplifier::configure(const Values& values, bool immediate) noexcept
{
    const auto drive = 0.01f * param(values, Param::ampGain);
    update(gain, 1.02f + 5.9f * drive * drive, immediate);
    update(bass, 0.83f * dbToGain(param(values, Param::ampBass)), immediate);
    update(middle, 1.07f * dbToGain(param(values, Param::ampMiddle)), immediate);
    update(treble, 0.95f * dbToGain(param(values, Param::ampTreble)), immediate);
    update(presence, 0.88f * dbToGain(param(values, Param::ampPresence)), immediate);
    update(sag, 0.018f * param(values, Param::ampSag), immediate);
    update(master, dbToGain(param(values, Param::ampMaster)), immediate);
    update(cut, 0.0088f * param(values, Param::ampCut), immediate);
    update(chime, param(values, Param::ampChime) >= 0.5f ? 0.92f : 0.0f, immediate);
}

Stereo ClassAAmplifier::process(Stereo input) noexcept
{
    const auto drive = gain.next(), chimeAmount = chime.next();
    const auto bassGain = bass.next(), midGain = middle.next(), trebleGain = treble.next();
    const auto presenceGain = presence.next(), sagAmount = sag.next(), cutAmount = cut.next();
    return oversampling.process(input, master.next(), [=, this](std::size_t channel, float sample)
    {
        auto& state = channels[channel];
        const auto coupled = sample - state.coupling.process(sample, couplingCorner);
        const auto top = coupled - state.chimeBand.process(coupled, chimeCorner);
        constexpr auto preampBias = 0.18f;
        const auto driven = saturate(drive * (coupled + chimeAmount * top) + preampBias) - saturate(preampBias);
        const auto low = state.bass.process(driven, bassCorner);
        const auto high = driven - state.treble.process(driven, trebleCorner);
        const auto tone = bassGain * low + midGain * (driven - low - high) + trebleGain * high;
        const auto load = state.supply.process(std::abs(tone), supplyCorner);
        const auto supply = 1.0f + sagAmount * load;
        const auto powerBias = 0.12f + 0.16f * load;
        const auto power = saturate(1.28f * tone / supply + powerBias) - saturate(powerBias);
        const auto warm = state.presence.process(power, presenceCorner);
        const auto voiced = warm + presenceGain * (power - warm);

        // At the capacitor port of a series RC circuit, the reflection is the previous incident wave.
        const auto reflected = state.cutReflectedWave;
        const auto incident = reflected + 2.0f * cutAdaptation * (voiced - reflected);
        state.cutReflectedWave = keepNormal(incident);
        const auto capacitorVoltage = 0.5f * (incident + reflected);
        return std::lerp(voiced, capacitorVoltage, cutAmount);
    });
}
} // namespace cyfrin
