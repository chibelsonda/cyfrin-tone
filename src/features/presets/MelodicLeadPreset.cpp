#include "features/presets/MelodicLeadPreset.h"

#include "features/amplifiers/AmpModel.h"

namespace cyfrin
{
Preset melodicLeadPreset() noexcept
{
    static constexpr std::array chain { Effect::gate, Effect::compressor, Effect::midBoostOverdrive, Effect::amp,
                                         Effect::cabinet, Effect::equalizer, Effect::delay, Effect::plateReverb };
    auto values = defaults();
    const auto set = [&](Param control, float value) { values[index(control)] = value; };
    for (const auto effect : chain)
        set(effectSwitches[static_cast<std::size_t>(effect)], 1.0f);
    set(Param::driveOn, 0.0f);
    set(Param::input, -4.0f);
    set(Param::output, -3.0f);

    set(Param::gateThreshold, -76.0f);
    set(Param::gateRelease, 235.0f);
    set(Param::compThreshold, -23.0f);
    set(Param::compRatio, 2.4f);
    set(Param::compAttack, 17.0f);
    set(Param::compRelease, 170.0f);
    set(Param::compMakeup, 2.0f);
    set(Param::midBoostDrive, 18.0f);
    set(Param::midBoostFocus, 780.0f);
    set(Param::midBoostMids, 5.0f);
    set(Param::midBoostLevel, -4.0f);

    set(Param::ampModel, static_cast<float>(index(AmpModel::orison)));
    set(Param::ampGain, 52.0f);
    set(Param::ampBass, 0.0f);
    set(Param::ampMiddle, 2.5f);
    set(Param::ampTreble, -1.0f);
    set(Param::ampPresence, 0.5f);
    set(Param::ampSag, 26.0f);
    set(Param::ampSustain, 54.0f);
    set(Param::ampSilk, 1.0f);
    set(Param::ampMaster, -4.0f);

    set(Param::cabLowCut, 78.0f);
    set(Param::cabHighCut, 6300.0f);
    set(Param::eqFrequency, 940.0f);
    set(Param::eqGain, 1.4f);
    set(Param::eqQ, 0.82f);
    set(Param::delayTime, 325.0f);
    set(Param::delayFeedback, 24.0f);
    set(Param::delayMix, 18.0f);
    set(Param::plateDecay, 2.6f);
    set(Param::platePreDelay, 26.0f);
    set(Param::plateMix, 14.0f);
    set(Param::plateDamping, 5100.0f);

    return { "melodic-lead", "Melodic Lead", "Instrumental lead", values, CabinetModel::foundry, chain };
}

Preset melodicLeadSustainPreset() noexcept
{
    auto preset = melodicLeadPreset();
    preset.id = "melodic-lead-sustain";
    preset.name = "Melodic Lead Sustain";
    preset.category = "Instrumental lead - Relay at -30 dB";
    preset.values[index(Param::compThreshold)] = -30.0f;
    return preset;
}
} // namespace cyfrin
