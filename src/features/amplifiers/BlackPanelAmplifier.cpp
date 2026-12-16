#include "features/amplifiers/BlackPanelAmplifier.h"

namespace cyfrin
{
void BlackPanelAmplifier::prepare(double rate, OversamplingMode mode) noexcept
{
    reset();
    oversampling.prepare(rate, mode);
    const auto innerRate = rate * oversamplingFactor(mode);
    couplingCoefficient = lowpassCoefficient(43.0f, innerRate);
    brightCoefficient = lowpassCoefficient(1730.0f, innerRate);
    bassCoefficient = lowpassCoefficient(152.0f, innerRate);
    trebleCoefficient = lowpassCoefficient(2680.0f, innerRate);
    supplyCoefficient = lowpassCoefficient(15.0f, innerRate);
    presenceCoefficient = lowpassCoefficient(4900.0f, innerRate);
    midBand = MidBand::design(static_cast<float>(prewarpFrequency(innerRate, 530.0)), 1.16f);
    for (auto* control : { &gain, &bright, &bass, &middle, &treble, &presence, &sag, &master })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void BlackPanelAmplifier::reset() noexcept
{
    channels = {};
    oversampling.reset();
}

void BlackPanelAmplifier::configure(const Values& values, bool immediate) noexcept
{
    const auto drive = param(values, Param::ampGain) * 0.01f;
    update(gain, 1.04f + 2.0f * drive * drive, immediate);
    update(bright, param(values, Param::ampBright) >= 0.5f ? 0.34f * (1.0f - drive) : 0.0f, immediate);
    update(bass, 0.92f * dbToGain(param(values, Param::ampBass)), immediate);
    update(middle, 0.49f * dbToGain(param(values, Param::ampMiddle)), immediate);
    update(treble, 1.12f * dbToGain(param(values, Param::ampTreble)), immediate);
    update(presence, dbToGain(param(values, Param::ampPresence)), immediate);
    update(sag, 0.009f * param(values, Param::ampSag), immediate);
    update(master, dbToGain(param(values, Param::ampMaster)), immediate);
}

Stereo BlackPanelAmplifier::process(Stereo input) noexcept
{
    const auto drive = gain.next(), bleed = bright.next();
    const auto bassGain = bass.next(), midGain = middle.next(), trebleGain = treble.next();
    const auto presenceGain = presence.next(), sagAmount = sag.next();
    return oversampling.process(input, master.next(), [=, this](std::size_t channel, float sample)
    {
        auto& state = channels[channel];
        const auto coupled = sample - state.coupling.process(sample, couplingCoefficient);
        // A volume-dependent bright path feeds the preamp's treble at low gain.
        const auto highInput = coupled - state.bright.process(coupled, brightCoefficient);
        constexpr float bias = 0.036f;
        const auto pre = saturate(drive * (coupled + bleed * highInput) + bias) - saturate(bias);
        const auto low = state.bass.process(pre, bassCoefficient);
        const auto upper = pre - state.treble.process(pre, trebleCoefficient);
        const auto mid = midBand.k * state.middle.process(pre, midBand).band;
        const auto shaped = pre + (bassGain - 1.0f) * low + (trebleGain - 1.0f) * upper + (midGain - 1.0f) * mid;
        const auto supply = 1.0f + sagAmount * state.supply.process(std::abs(shaped), supplyCoefficient);
        const auto power = 1.21f * saturate(0.83f * shaped / supply);
        const auto base = state.presence.process(power, presenceCoefficient);
        return base + presenceGain * (power - base);
    });
}
} // namespace cyfrin
