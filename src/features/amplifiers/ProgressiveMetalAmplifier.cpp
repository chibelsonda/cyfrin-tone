#include "features/amplifiers/ProgressiveMetalAmplifier.h"

namespace cyfrin
{
void ProgressiveMetalAmplifier::prepare(double rate, OversamplingMode mode) noexcept
{
    reset();
    oversampling.prepare(rate, mode);
    const auto innerRate = rate * oversamplingFactor(mode);
    couplingCorner = lowpassCoefficient(51.0f, innerRate);
    crossoverCorner = lowpassCoefficient(195.0f, innerRate);
    upperToneCorner = lowpassCoefficient(4850.0f, innerRate);
    interstageCorner = lowpassCoefficient(64.0f, innerRate);
    bassCorner = lowpassCoefficient(224.0f, innerRate);
    trebleCorner = lowpassCoefficient(1780.0f, innerRate);
    supplyCorner = lowpassCoefficient(19.0f, innerRate);
    presenceCorner = lowpassCoefficient(4230.0f, innerRate);
    contourCoefficients = StateVariableFilter<float>::design(
        static_cast<float>(prewarpFrequency(innerRate, 360.0)), 0.88f);
    for (auto* control : { &lowDrive, &upperDrive, &bass, &middle, &treble, &presence, &sag, &master, &contour })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void ProgressiveMetalAmplifier::reset() noexcept
{
    channels = {};
    oversampling.reset();
}

void ProgressiveMetalAmplifier::configure(const Values& values, bool immediate) noexcept
{
    const auto drive = 0.01f * param(values, Param::ampGain);
    update(lowDrive, 1.04f + (1.3f + 0.055f * param(values, Param::ampLowDrive)) * drive * drive, immediate);
    update(upperDrive, 1.10f + 10.5f * drive * drive, immediate);
    update(bass, 0.97f * dbToGain(param(values, Param::ampBass)), immediate);
    update(middle, 0.93f * dbToGain(param(values, Param::ampMiddle)), immediate);
    update(treble, 0.83f * dbToGain(param(values, Param::ampTreble)), immediate);
    update(presence, 0.92f * dbToGain(param(values, Param::ampPresence)), immediate);
    update(sag, 0.011f * param(values, Param::ampSag), immediate);
    update(master, dbToGain(param(values, Param::ampMaster)), immediate);
    update(contour, param(values, Param::ampContour) >= 0.5f ? 0.40f : 0.0f, immediate);
}

Stereo ProgressiveMetalAmplifier::process(Stereo input) noexcept
{
    const auto lowGain = lowDrive.next(), highGain = upperDrive.next(), contourAmount = contour.next();
    const auto bassGain = bass.next(), midGain = middle.next(), trebleGain = treble.next();
    const auto presenceGain = presence.next(), sagAmount = sag.next();
    return oversampling.process(input, master.next(), [=, this](std::size_t channel, float sample)
    {
        auto& state = channels[channel];
        const auto coupled = sample - state.coupling.process(sample, couplingCorner);
        const auto lows = state.crossover.process(coupled, crossoverCorner);
        const auto highs = coupled - lows;
        constexpr auto lowBias = 0.10f, highBias = -0.28f;
        const auto lowStage = saturate(lowGain * lows + lowBias) - saturate(lowBias);
        const auto highStage = saturate(highGain * highs + highBias) - saturate(highBias);
        const auto combined = lowStage + state.upperTone.process(highStage, upperToneCorner);
        const auto preamp = combined - state.interstage.process(combined, interstageCorner);

        const auto low = state.bass.process(preamp, bassCorner);
        const auto high = preamp - state.treble.process(preamp, trebleCorner);
        const auto tone = bassGain * low + midGain * (preamp - low - high) + trebleGain * high;
        const auto supply = 1.0f + sagAmount * state.supply.process(std::abs(tone), supplyCorner);
        const auto power = saturate(1.18f * tone / supply);
        const auto warm = state.presence.process(power, presenceCorner);
        const auto voiced = warm + presenceGain * (power - warm);
        return voiced - contourAmount * state.contourFilter.process(voiced, contourCoefficients).band;
    });
}
} // namespace cyfrin
