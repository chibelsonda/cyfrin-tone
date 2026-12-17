#include "features/amplifiers/RedvaleAmplifier.h"

namespace cyfrin
{
void RedvaleAmplifier::prepare(double rate, OversamplingMode mode) noexcept
{
    reset();
    oversampling.prepare(rate, mode);
    const auto innerRate = rate * oversamplingFactor(mode);
    inputCorner = lowpassCoefficient(40.0f, innerRate);
    brightCorner = lowpassCoefficient(2260.0f, innerRate);
    couplingCorner = lowpassCoefficient(49.0f, innerRate);
    interstageCorner = lowpassCoefficient(9800.0f, innerRate);
    bassCorner = lowpassCoefficient(190.0f, innerRate);
    trebleCorner = lowpassCoefficient(1250.0f, innerRate);
    supplyCorner = lowpassCoefficient(12.0f, innerRate);
    presenceCorner = lowpassCoefficient(3100.0f, innerRate);
    normalShelfCorner = lowpassCoefficient(1700.0f, innerRate);
    normalTopCorner = lowpassCoefficient(3500.0f, innerRate);
    lowResonance = StateVariableFilter<float>::design(static_cast<float>(prewarpFrequency(innerRate, 117.0)), 1.05f);
    normalMidDip = StateVariableFilter<float>::design(static_cast<float>(prewarpFrequency(innerRate, 240.0)), 0.55f);
    overdriveMidDip = StateVariableFilter<float>::design(static_cast<float>(prewarpFrequency(innerRate, 225.0)), 1.25f);
    for (auto* control : { &firstGain, &secondGain, &inputShelf, &bass, &middle, &treble, &presence, &depth, &sag, &master,
                           &overdriveVoicing })
        setSpeed(*control, 12.0f, rate);
    configure(defaults(), true);
}

void RedvaleAmplifier::reset() noexcept
{
    channels = {};
    oversampling.reset();
}

void RedvaleAmplifier::configure(const Values& values, bool immediate) noexcept
{
    const auto overdrive = param(values, Param::redvaleOverdrive) > 0.5f;
    const auto crunch = param(values, Param::redvaleCrunch) > 0.5f;
    if (overdrive)
    {
        const auto drive = 0.01f * param(values, Param::ampGain);
        const auto lead = std::clamp((drive - 0.62f) / 0.33f, 0.0f, 1.0f);
        const auto leadBoost = 70.0f * lead * lead * lead;
        update(firstGain, 1.2f + 5.0f * drive + leadBoost, immediate);
        update(secondGain, 1.0f + 1.5f * drive + leadBoost, immediate);
        update(inputShelf, 0.0f, immediate);
    }
    else
    {
        const auto normalGain = 0.01f * param(values, Param::redvaleNormalGain);
        const auto bright = param(values, Param::redvaleBright) > 0.5f;
        // The measured gain sweep reaches clipping sooner in Crunch. Clean adds
        // treble before clipping, so Bright also changes how upper notes break up.
        update(firstGain, crunch ? 49.25f * std::pow(normalGain, 1.88f)
                                 : 9.16f * std::pow(normalGain, 1.37f), immediate);
        update(secondGain, crunch ? 2.58f : 0.319f, immediate);
        update(inputShelf, (crunch ? 0.0f : 1.585f) + (bright ? (crunch ? 0.94f : 1.97f) : 0.0f), immediate);
    }
    update(overdriveVoicing, overdrive ? 1.0f : 0.0f, immediate);
    update(bass, dbToGain(param(values, Param::ampBass)), immediate);
    update(middle, dbToGain(param(values, Param::ampMiddle)), immediate);
    update(treble, dbToGain(param(values, Param::ampTreble)), immediate);
    update(presence, dbToGain(param(values, Param::ampPresence)) - 1.0f, immediate);
    update(depth, dbToGain(param(values, Param::ampDepth)) - 1.0f, immediate);
    update(sag, 0.004f * param(values, Param::ampSag), immediate);
    const auto level = param(values, overdrive ? Param::ampMaster : Param::redvaleNormalMaster);
    const auto channelLevel = overdrive ? 0.27f : (crunch ? 0.176f : 0.404f);
    // Standby ramps the output to silence while retaining the prepared circuit histories.
    update(master, param(values, Param::redvaleStandby) > 0.5f ? 0.0f : channelLevel * dbToGain(level), immediate);
}

Stereo RedvaleAmplifier::process(Stereo input) noexcept
{
    const auto inputGain = firstGain.next(), stageGain = secondGain.next();
    const auto shelfGain = inputShelf.next();
    const auto bassGain = bass.next(), midGain = middle.next(), trebleGain = treble.next();
    const auto presenceGain = presence.next(), depthGain = depth.next(), sagAmount = sag.next();
    const auto voicing = overdriveVoicing.next();
    const auto bias = std::lerp(-0.106f, -0.31f, voicing);
    const auto biasOffset = saturate(bias);
    return oversampling.process(input, master.next(), [=, this](std::size_t channel, float sample)
    {
        auto& state = channels[channel];
        const auto coupled = sample - state.inputCoupling.process(sample, inputCorner);
        const auto focused = coupled + shelfGain * (coupled - state.bright.process(coupled, brightCorner));
        const auto first = saturate(inputGain * focused + bias) - biasOffset;
        const auto interstage = first - state.interstageCoupling.process(first, couplingCorner);
        const auto clipped = saturate(stageGain * state.interstageTone.process(interstage, interstageCorner));
        const auto low = state.bass.process(clipped, bassCorner);
        const auto high = clipped - state.treble.process(clipped, trebleCorner);
        const auto tone = bassGain * low + midGain * (clipped - low - high) + trebleGain * high;
        const auto supply = 1.0f + sagAmount * state.supply.process(std::abs(tone), supplyCorner);
        const auto power = saturate(1.28f * tone / supply);

        // Keep both voicings running so the 12 ms channel ramp can blend their filter outputs.
        const auto lowBand = state.lowResonance.process(power, lowResonance).band;
        const auto highBand = power - state.presence.process(power, presenceCorner);
        const auto overdriveCut = 0.60f * state.overdriveMidDip.process(power, overdriveMidDip).band;
        const auto overdriveTone = power + (0.25f + 0.55f * depthGain) * lowBand - overdriveCut + presenceGain * highBand;

        // Normal combines a bass resonance and a mid dip with a shelf and a soft top roll-off.
        const auto normalCut = 0.23f * state.normalMidDip.process(power, normalMidDip).band;
        const auto normalHigh = power - state.normalShelf.process(power, normalShelfCorner);
        const auto normalTone = power + (1.36f + 0.55f * depthGain) * lowBand - normalCut
                              + 1.13f * normalHigh + presenceGain * highBand;
        const auto normalTop = normalTone - state.normalTop.process(normalTone, normalTopCorner);
        return -std::lerp(normalTone - 0.187f * normalTop, overdriveTone, voicing);
    });
}
} // namespace cyfrin
