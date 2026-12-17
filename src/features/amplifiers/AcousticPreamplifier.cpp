#include "features/amplifiers/AcousticPreamplifier.h"

namespace cyfrin
{
void AcousticPreamplifier::prepare(double rate, OversamplingMode mode) noexcept
{
    reset();
    oversampling.prepare(rate, mode);
    oversampledRate = rate * oversamplingFactor(mode);
    couplingCorner = lowpassCoefficient(42.0f, oversampledRate);
    bandwidthCorner = lowpassCoefficient(14600.0f, oversampledRate);
    bassCorner = lowpassCoefficient(152.0f, oversampledRate);
    midBand = StateVariableFilter<float>::design(
        static_cast<float>(prewarpFrequency(oversampledRate, 940.0)), 1.13f);
    trebleCorner = lowpassCoefficient(3550.0f, oversampledRate);
    presenceCorner = lowpassCoefficient(6200.0f, oversampledRate);
    supplyCorner = lowpassCoefficient(16.0f, oversampledRate);
    for (auto* control : { &gain, &bass, &middle, &treble, &presence, &sag, &master, &notchFrequency, &notch })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void AcousticPreamplifier::reset() noexcept
{
    channels = {};
    oversampling.reset();
}

void AcousticPreamplifier::configure(const Values& values, bool immediate) noexcept
{
    const auto drive = 0.01f * param(values, Param::ampGain);
    update(gain, 0.90f + 3.0f * drive * drive, immediate);
    update(bass, dbToGain(param(values, Param::ampBass)) - 1.0f, immediate);
    update(middle, midBand.k * (dbToGain(param(values, Param::ampMiddle)) - 1.0f), immediate);
    update(treble, dbToGain(param(values, Param::ampTreble)) - 1.0f, immediate);
    update(presence, dbToGain(param(values, Param::ampPresence)) - 1.0f, immediate);
    update(sag, 0.005f * param(values, Param::ampSag), immediate);
    // Leave 2 dB more output headroom for strong pickup transients without changing breakup or notch depth.
    update(master, dbToGain(param(values, Param::ampMaster) - 2.0f), immediate);
    update(notchFrequency, static_cast<float>(prewarpFrequency(oversampledRate, param(values, Param::ampNotchFrequency))), immediate);
    update(notch, param(values, Param::ampNotch) >= 0.5f ? 0.98f : 0.0f, immediate);
}

Stereo AcousticPreamplifier::process(Stereo input) noexcept
{
    const auto inputGain = gain.next(), notchAmount = notch.next();
    const auto bassGain = bass.next(), midGain = middle.next(), trebleGain = treble.next();
    const auto presenceGain = presence.next(), sagAmount = sag.next();
    const auto notchBand = StateVariableFilter<float>::design(notchFrequency.next(), 0.17f);
    return oversampling.process(input, master.next(), [=, this](std::size_t channel, float sample)
    {
        auto& state = channels[channel];
        const auto coupled = sample - state.coupling.process(sample, couplingCorner);
        constexpr auto inputRail = 2.5f;
        const auto preamp = inputRail * saturate(inputGain * coupled / inputRail);
        const auto filtered = state.bandwidth.process(preamp, bandwidthCorner);

        const auto low = state.bass.process(filtered, bassCorner);
        const auto mid = state.middle.process(filtered, midBand).band;
        const auto high = filtered - state.treble.process(filtered, trebleCorner);
        const auto tone = filtered + bassGain * low + midGain * mid + trebleGain * high;
        const auto voiced = tone + presenceGain * (tone - state.presence.process(tone, presenceCorner));
        const auto supply = 1.0f + sagAmount * state.supply.process(std::abs(voiced), supplyCorner);
        const auto level = voiced / supply;
        return level - notchAmount * notchBand.k * state.notch.process(level, notchBand).band;
    });
}
} // namespace cyfrin
