#include "features/amplifiers/HotRoddedLeadAmplifier.h"

namespace cyfrin
{
void HotRoddedLeadAmplifier::prepare(double rate, OversamplingMode mode) noexcept
{
    reset();
    oversampling.prepare(rate, mode);
    const auto innerRate = rate * oversamplingFactor(mode);
    couplingCorner = lowpassCoefficient(78.0f, innerRate);
    interstageCorner = lowpassCoefficient(112.0f, innerRate);
    cascadeCouplingCorner = lowpassCoefficient(136.0f, innerRate);
    cascadeToneCorner = lowpassCoefficient(6800.0f, innerRate);
    focusCoefficients = StateVariableFilter<float>::design(
        static_cast<float>(prewarpFrequency(innerRate, 950.0)), 0.82f);
    bassCorner = lowpassCoefficient(228.0f, innerRate);
    trebleCorner = lowpassCoefficient(1920.0f, innerRate);
    supplyCorner = lowpassCoefficient(9.5f, innerRate);
    presenceCorner = lowpassCoefficient(3680.0f, innerRate);
    for (auto* control : { &drive, &bass, &middle, &treble, &presence, &sag, &master, &focus, &cascade })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void HotRoddedLeadAmplifier::reset() noexcept
{
    channels = {};
    oversampling.reset();
}

void HotRoddedLeadAmplifier::configure(const Values& values, bool immediate) noexcept
{
    update(drive, param(values, Param::ampGain) * 0.01f, immediate);
    update(bass, 0.78f * dbToGain(param(values, Param::ampBass)), immediate);
    update(middle, 1.07f * dbToGain(param(values, Param::ampMiddle)), immediate);
    update(treble, 0.86f * dbToGain(param(values, Param::ampTreble)), immediate);
    update(presence, 0.92f * dbToGain(param(values, Param::ampPresence)), immediate);
    update(sag, 0.016f * param(values, Param::ampSag), immediate);
    update(master, dbToGain(param(values, Param::ampMaster)), immediate);
    update(focus, 0.0105f * param(values, Param::ampFocus), immediate);
    update(cascade, param(values, Param::ampCascade) >= 0.5f ? 1.0f : 0.0f, immediate);
}

Stereo HotRoddedLeadAmplifier::process(Stereo input) noexcept
{
    const auto driveAmount = drive.next();
    const auto firstGain = 1.17f + 8.2f * driveAmount * driveAmount;
    const auto secondGain = 1.07f + 1.35f * driveAmount;
    const auto focusAmount = focus.next(), cascadeAmount = cascade.next();
    const auto bassGain = bass.next(), midGain = middle.next(), trebleGain = treble.next();
    const auto presenceGain = presence.next(), sagAmount = sag.next();
    return oversampling.process(input, master.next(), [=, this](std::size_t channel, float sample)
    {
        auto& state = channels[channel];
        const auto coupled = sample - state.coupling.process(sample, couplingCorner);
        const auto focused = coupled + focusAmount * state.focusFilter.process(coupled, focusCoefficients).band;
        constexpr auto firstBias = 0.11f, secondBias = -0.29f;
        const auto first = saturate(firstGain * focused + firstBias) - saturate(firstBias);
        const auto ac = first - state.interstage.process(first, interstageCorner);
        const auto second = saturate(secondGain * ac + secondBias) - saturate(secondBias);

        // Keep the third stage's filter state current while Cascade is off.
        const auto cascadeAc = second - state.cascadeCoupling.process(second, cascadeCouplingCorner);
        const auto third = saturate(2.1f * state.cascadeTone.process(cascadeAc, cascadeToneCorner));
        const auto preamp = std::lerp(second, third, cascadeAmount);
        const auto low = state.bass.process(preamp, bassCorner);
        const auto high = preamp - state.treble.process(preamp, trebleCorner);
        const auto tone = bassGain * low + midGain * (preamp - low - high) + trebleGain * high;
        const auto supply = 1.0f + sagAmount * state.supply.process(std::abs(tone), supplyCorner);
        constexpr auto powerBias = 0.16f;
        const auto power = saturate(1.12f * tone / supply + powerBias) - saturate(powerBias);
        const auto warm = state.presence.process(power, presenceCorner);
        return warm + presenceGain * (power - warm);
    });
}
} // namespace cyfrin
