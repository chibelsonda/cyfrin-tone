#include "features/amplifiers/VintageCrunchAmplifier.h"

namespace cyfrin
{
void VintageCrunchAmplifier::prepare(double rate, OversamplingMode mode) noexcept
{
    reset();
    oversampling.prepare(rate, mode);
    const auto innerRate = rate * oversamplingFactor(mode);
    normalCoupling = lowpassCoefficient(41.0f, innerRate);
    normalTone = lowpassCoefficient(3150.0f, innerRate);
    brightCoupling = lowpassCoefficient(138.0f, innerRate);
    brightTone = lowpassCoefficient(1310.0f, innerRate);
    interstage = lowpassCoefficient(47.0f, innerRate);
    bassCorner = lowpassCoefficient(235.0f, innerRate);
    trebleCorner = lowpassCoefficient(1820.0f, innerRate);
    supplyCorner = lowpassCoefficient(8.3f, innerRate);
    presenceCorner = lowpassCoefficient(3670.0f, innerRate);
    for (auto* control : { &gain, &bass, &middle, &treble, &presence, &sag, &master, &channelMix, &boost })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void VintageCrunchAmplifier::reset() noexcept
{
    channels = {};
    oversampling.reset();
}

void VintageCrunchAmplifier::configure(const Values& values, bool immediate) noexcept
{
    const auto drive = 0.01f * param(values, Param::ampGain);
    update(gain, 1.04f + 5.4f * drive * drive, immediate);
    update(bass, 0.86f * dbToGain(param(values, Param::ampBass)), immediate);
    update(middle, 0.88f * dbToGain(param(values, Param::ampMiddle)), immediate);
    update(treble, 0.91f * dbToGain(param(values, Param::ampTreble)), immediate);
    update(presence, 0.90f * dbToGain(param(values, Param::ampPresence)), immediate);
    update(sag, 0.019f * param(values, Param::ampSag), immediate);
    update(master, dbToGain(param(values, Param::ampMaster)), immediate);
    update(channelMix, 0.01f * param(values, Param::ampChannelMix), immediate);
    update(boost, param(values, Param::ampBoost) >= 0.5f ? 1.9f : 1.0f, immediate);
}

Stereo VintageCrunchAmplifier::process(Stereo input) noexcept
{
    const auto drive = gain.next(), mix = channelMix.next(), stageGain = boost.next();
    const auto lowGain = bass.next(), midGain = middle.next(), highGain = treble.next();
    const auto sagAmount = sag.next(), presenceGain = presence.next();
    return oversampling.process(input, master.next(), [=, this](std::size_t channel, float sample)
    {
        auto& state = channels[channel];
        const auto normal = sample - state.normalCoupling.process(sample, normalCoupling);
        const auto rounded = state.normalTone.process(normal, normalTone);
        const auto bright = sample - state.brightCoupling.process(sample, brightCoupling);
        const auto top = bright - state.brightTone.process(bright, brightTone);
        constexpr float normalBias = 0.15f, brightBias = -0.19f;
        const auto normalStage = saturate(drive * rounded + normalBias) - saturate(normalBias);
        const auto brightStage = saturate(drive * (0.94f * bright + 0.54f * top) + brightBias) - saturate(brightBias);
        const auto blended = std::lerp(normalStage, brightStage, mix);
        const auto coupled = blended - state.interstage.process(blended, interstage);
        const auto driver = saturate(stageGain * coupled);
        const auto low = state.bass.process(driver, bassCorner);
        const auto high = driver - state.treble.process(driver, trebleCorner);
        const auto tone = lowGain * low + midGain * (driver - low - high) + highGain * high;
        const auto supply = 1.0f + sagAmount * state.supply.process(std::abs(tone), supplyCorner);
        constexpr auto powerBias = 0.11f;
        const auto power = saturate(1.17f * tone / supply + powerBias) - saturate(powerBias);
        const auto voiced = state.presence.process(power, presenceCorner);
        return voiced + presenceGain * (power - voiced);
    });
}
} // namespace cyfrin
