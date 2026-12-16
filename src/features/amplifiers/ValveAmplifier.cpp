#include "features/amplifiers/ValveAmplifier.h"

namespace cyfrin
{
void ValveAmplifier::prepare(double sampleRate, OversamplingMode mode) noexcept
{
    *this = ValveAmplifier {};
    const auto innerRate = sampleRate * oversamplingFactor(mode);
    lowCoefficient = lowpassCoefficient(285.0f, innerRate);
    highCoefficient = lowpassCoefficient(2400.0f, innerRate);
    sagCoefficient = lowpassCoefficient(11, innerRate);
    guitarCut = lowpassCoefficient(5900, innerRate);
    depthCoefficient = lowpassCoefficient(145.0f, innerRate);
    for (auto* control : { &gain, &bass, &middle, &treble, &presence, &sag, &level, &depth })
        setSpeed(*control, 12, sampleRate);
    waveshaper.prepare(sampleRate, mode);
}

void ValveAmplifier::configure(const Values& values, bool immediate) noexcept
{
    const auto amount = param(values, Param::ampGain) * 0.01f;
    update(gain, 0.95f + 5.4f * amount * amount, immediate);
    update(bass, dbToGain(param(values, Param::ampBass)), immediate);
    update(middle, dbToGain(param(values, Param::ampMiddle)), immediate);
    update(treble, dbToGain(param(values, Param::ampTreble)), immediate);
    update(presence, dbToGain(param(values, Param::ampPresence)), immediate);
    update(sag, param(values, Param::ampSag) * 0.024f, immediate);
    update(level, dbToGain(param(values, Param::ampMaster)), immediate);
    update(depth, dbToGain(param(values, Param::ampDepth)) - 1.0f, immediate);
}

Stereo ValveAmplifier::process(Stereo samples) noexcept
{
    const auto boost = gain.next();
    const auto outputLevel = level.next();
    const auto lowGain = bass.next();
    const auto middleGain = middle.next();
    const auto highGain = treble.next();
    const auto presenceGain = presence.next();
    const auto sagAmount = sag.next();
    const auto depthBoost = depth.next();
    return waveshaper.process(samples, outputLevel,
        [this, boost, lowGain, middleGain, highGain, presenceGain, sagAmount, depthBoost](std::size_t channel, float input)
        {
            auto& state = channels[channel];
            const auto bassBand = state.low.process(input, lowCoefficient);
            const auto supply = 1.0f + sagAmount * state.sag.process(std::abs(input), sagCoefficient);
            const auto biased = (input - 0.35f * bassBand) * boost / supply + 0.11f;
            const auto pre = saturate(biased) - saturate(0.11f) + bassBand * 0.35f * lowGain;
            const auto high = pre - state.high.process(pre, highCoefficient);
            const auto mid = pre - high - bassBand * 0.35f;
            const auto power = saturate(1.22f * (bassBand * 0.35f * lowGain + mid * middleGain + high * highGain));
            const auto warm = state.tone.process(power, guitarCut);
            const auto voiced = warm + presenceGain * (power - warm);
            const auto lowEnd = state.depth.process(power, depthCoefficient);
            return depthBoost == 0.0f ? voiced : voiced + depthBoost * lowEnd;
        });
}
} // namespace cyfrin
