#include "TestSuites.h"
#include "TestSupport.h"
#include "features/presets/EffectPreset.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>

namespace cyfrin::test
{
namespace
{
/// Verify the effect file format, including optional settings added after its first release.
void effectPresetFiles()
{
    using cyfrin::Effect;
    using cyfrin::Param;
    const auto defaults = cyfrin::defaults();
    for (std::size_t i = 0; i < cyfrin::effectCount; ++i)
    {
        const auto effect = static_cast<Effect>(i);
        const auto ids = cyfrin::effectPresetParameters(effect);
        cyfrin::EffectPreset preset { effect };
        for (std::size_t j = 0; j < ids.size(); ++j)
            preset.settings[j] = defaults[cyfrin::index(ids[j])];
        const auto data = cyfrin::encodeEffectPreset(preset);
        const auto restored = cyfrin::decodeEffectPreset(data);
        expect(restored && restored->effect == effect && restored->settings == preset.settings,
               "A module preset lost settings during round-trip");
        expect(data.find(cyfrin::parameters[cyfrin::index(cyfrin::effectSwitches[i])].id) == std::string::npos,
               "An effect preset captured the module bypass state");
    }
    const auto amp = cyfrin::effectPresetParameters(Effect::amp);
    expect(std::find(amp.begin(), amp.end(), Param::namOutput) != amp.end(), "Amp preset omitted the capture trim");
    const auto positionOf = [amp](Param parameter)
    {
        const auto found = std::ranges::find(amp, parameter);
        expect(found != amp.end(), "Amp preset omitted its model or controls");
        return static_cast<std::size_t>(found - amp.begin());
    };
    const auto model = positionOf(Param::ampModel);
    cyfrin::EffectPreset ampPreset { Effect::amp };
    for (std::size_t i = 0; i < amp.size(); ++i)
        ampPreset.settings[i] = defaults[cyfrin::index(amp[i])];
    ampPreset.settings[model] = 1.0f;
    const auto emitted = cyfrin::encodeEffectPreset(ampPreset);
    const auto preModel = cyfrin::decodeEffectPreset(emitted.substr(0, emitted.find("amp_model=")));
    const auto harbor = cyfrin::decodeEffectPreset(emitted.substr(0, emitted.find("amp_depth=")));
    expect(preModel && preModel->settings[model] == 0.0f, "Old amp preset did not select Vesper");
    expect(harbor && harbor->settings[model] == 1.0f, "Version 41 amp preset did not retain Harbor");
    ampPreset.settings[model] = 2.0f;
    ampPreset.settings[positionOf(Param::ampBright)] = 0.0f;
    const auto sterlingAmp = cyfrin::encodeEffectPreset(ampPreset);
    const auto oldSterling = cyfrin::decodeEffectPreset(sterlingAmp.substr(0, sterlingAmp.find("amp_bias=")));
    expect(oldSterling && oldSterling->settings == ampPreset.settings, "Version 42 amp preset lost Sterling or its Bright setting");
    ampPreset.settings[model] = 3.0f;
    ampPreset.settings[positionOf(Param::ampBias)] = 70.0f;
    const auto fieldnote = cyfrin::encodeEffectPreset(ampPreset);
    const auto oldFieldnote = cyfrin::decodeEffectPreset(fieldnote.substr(0, fieldnote.find("amp_resonance=")));
    expect(oldFieldnote && oldFieldnote->settings == ampPreset.settings, "Version 43 amp preset lost Fieldnote or its Bias setting");
    ampPreset.settings[model] = 4.0f;
    ampPreset.settings[positionOf(Param::ampResonance)] = 5.3f;
    ampPreset.settings[positionOf(Param::ampTight)] = 1.0f;
    const auto ironwake = cyfrin::encodeEffectPreset(ampPreset);
    const auto modernAmp = cyfrin::decodeEffectPreset(ironwake);
    expect(modernAmp && modernAmp->settings == ampPreset.settings, "New amp preset lost Ironwake or its voicing controls");
    expect(!cyfrin::decodeEffectPreset(ironwake.substr(0, ironwake.find("amp_tight="))),
           "Incomplete Ironwake preset was accepted");
    const auto oldIronwake = cyfrin::decodeEffectPreset(ironwake.substr(0, ironwake.find("amp_cut=")));
    expect(oldIronwake && oldIronwake->settings == ampPreset.settings, "Version 44 amp preset lost Ironwake or its settings");
    ampPreset.settings[model] = 5.0f;
    ampPreset.settings[positionOf(Param::ampCut)] = 29.0f;
    ampPreset.settings[positionOf(Param::ampChime)] = 1.0f;
    const auto crownline = cyfrin::encodeEffectPreset(ampPreset);
    const auto classA = cyfrin::decodeEffectPreset(crownline);
    expect(classA && classA->settings == ampPreset.settings, "New amp preset lost Crownline or its voicing controls");
    expect(!cyfrin::decodeEffectPreset(crownline.substr(0, crownline.find("amp_chime="))),
           "Incomplete Crownline preset was accepted");
    const auto oldCrownline = cyfrin::decodeEffectPreset(crownline.substr(0, crownline.find("amp_channel_mix=")));
    expect(oldCrownline && oldCrownline->settings == ampPreset.settings, "Version 45 amp preset lost Crownline or its settings");
    ampPreset.settings[model] = 6.0f;
    ampPreset.settings[positionOf(Param::ampChannelMix)] = 46.0f;
    ampPreset.settings[positionOf(Param::ampBoost)] = 1.0f;
    const auto rookwell = cyfrin::encodeEffectPreset(ampPreset);
    const auto vintageCrunch = cyfrin::decodeEffectPreset(rookwell);
    expect(vintageCrunch && vintageCrunch->settings == ampPreset.settings, "New amp preset lost Rookwell or its voicing controls");
    expect(!cyfrin::decodeEffectPreset(rookwell.substr(0, rookwell.find("amp_boost="))),
           "Incomplete Rookwell preset was accepted");
    const auto oldRookwell = cyfrin::decodeEffectPreset(rookwell.substr(0, rookwell.find("amp_damping=")));
    expect(oldRookwell && oldRookwell->settings == ampPreset.settings, "Version 46 amp preset lost the Rookwell settings");
    ampPreset.settings[model] = 7.0f;
    ampPreset.settings[positionOf(Param::ampDamping)] = 58.0f;
    ampPreset.settings[positionOf(Param::ampLead)] = 1.0f;
    const auto northwick = cyfrin::encodeEffectPreset(ampPreset);
    const auto classicRock = cyfrin::decodeEffectPreset(northwick);
    expect(classicRock && classicRock->settings == ampPreset.settings, "New amp preset lost Northwick or its voicing controls");
    expect(!cyfrin::decodeEffectPreset(northwick.substr(0, northwick.find("amp_lead="))),
           "Incomplete Northwick preset was accepted");
    const auto oldNorthwick = cyfrin::decodeEffectPreset(northwick.substr(0, northwick.find("amp_focus=")));
    expect(oldNorthwick && oldNorthwick->settings == ampPreset.settings, "Version 47 amp preset lost the Northwick settings");
    ampPreset.settings[model] = static_cast<float>(cyfrin::index(cyfrin::AmpModel::loxley));
    ampPreset.settings[positionOf(Param::ampFocus)] = 48.0f;
    ampPreset.settings[positionOf(Param::ampCascade)] = 1.0f;
    const auto loxley = cyfrin::encodeEffectPreset(ampPreset);
    const auto hotRoddedLead = cyfrin::decodeEffectPreset(loxley);
    expect(hotRoddedLead && hotRoddedLead->settings == ampPreset.settings, "Loxley amp preset lost its voicing controls");
    const auto incompleteLoxley = loxley.substr(0, loxley.find("amp_cascade="));
    expect(!cyfrin::decodeEffectPreset(incompleteLoxley), "Incomplete Loxley preset was accepted");
    expect(!cyfrin::decodeEffectPreset(incompleteLoxley + "amp_cascade=0.5\n"), "Fractional Cascade switch value was accepted");
    const auto oldLoxley = cyfrin::decodeEffectPreset(loxley.substr(0, loxley.find("amp_bloom=")));
    expect(oldLoxley && oldLoxley->settings == ampPreset.settings, "Version 48 amp preset lost the Loxley settings");
    ampPreset.settings[model] = static_cast<float>(cyfrin::index(cyfrin::AmpModel::juniper));
    ampPreset.settings[positionOf(Param::ampBloom)] = 58.0f;
    ampPreset.settings[positionOf(Param::ampFat)] = 1.0f;
    const auto juniper = cyfrin::encodeEffectPreset(ampPreset);
    const auto blues = cyfrin::decodeEffectPreset(juniper);
    expect(blues && blues->settings == ampPreset.settings, "Juniper amp preset lost its voicing controls");
    const auto incompleteJuniper = juniper.substr(0, juniper.find("amp_fat="));
    expect(!cyfrin::decodeEffectPreset(incompleteJuniper), "Incomplete Juniper preset was accepted");
    expect(!cyfrin::decodeEffectPreset(incompleteJuniper + "amp_fat=0.5\n"), "Fractional Fat switch value was accepted");
    const auto oldJuniper = cyfrin::decodeEffectPreset(juniper.substr(0, juniper.find("amp_sustain=")));
    expect(oldJuniper && oldJuniper->settings == ampPreset.settings, "Version 49 amp preset lost the Juniper settings");
    ampPreset.settings[model] = static_cast<float>(cyfrin::index(cyfrin::AmpModel::orison));
    ampPreset.settings[positionOf(Param::ampSustain)] = 56.0f;
    ampPreset.settings[positionOf(Param::ampSilk)] = 1.0f;
    const auto orison = cyfrin::encodeEffectPreset(ampPreset);
    const auto melodicLead = cyfrin::decodeEffectPreset(orison);
    expect(melodicLead && melodicLead->settings == ampPreset.settings, "Orison amp preset lost its voicing controls");
    const auto incompleteOrison = orison.substr(0, orison.find("amp_silk="));
    expect(!cyfrin::decodeEffectPreset(incompleteOrison), "Incomplete Orison preset was accepted");
    expect(!cyfrin::decodeEffectPreset(incompleteOrison + "amp_silk=0.5\n"), "Fractional Silk switch value was accepted");
    const auto oldOrison = cyfrin::decodeEffectPreset(orison.substr(0, orison.find("amp_low_drive=")));
    expect(oldOrison && oldOrison->settings == ampPreset.settings, "Version 50 amp preset lost the Orison settings");
    ampPreset.settings[model] = static_cast<float>(cyfrin::index(cyfrin::AmpModel::strata));
    ampPreset.settings[positionOf(Param::ampLowDrive)] = 28.0f;
    ampPreset.settings[positionOf(Param::ampContour)] = 1.0f;
    const auto strata = cyfrin::encodeEffectPreset(ampPreset);
    const auto progressiveMetal = cyfrin::decodeEffectPreset(strata);
    expect(progressiveMetal && progressiveMetal->settings == ampPreset.settings, "Strata amp preset lost its voicing controls");
    const auto incompleteStrata = strata.substr(0, strata.find("amp_contour="));
    expect(!cyfrin::decodeEffectPreset(incompleteStrata), "Incomplete Strata preset was accepted");
    expect(!cyfrin::decodeEffectPreset(incompleteStrata + "amp_contour=0.5\n"), "Fractional Contour switch value was accepted");
    const auto oldStrata = cyfrin::decodeEffectPreset(strata.substr(0, strata.find("amp_warmth=")));
    expect(oldStrata && oldStrata->settings == ampPreset.settings, "Version 51 amp preset lost the Strata settings");
    ampPreset.settings[model] = static_cast<float>(cyfrin::index(cyfrin::AmpModel::marlow));
    ampPreset.settings[positionOf(Param::ampWarmth)] = 46.0f;
    ampPreset.settings[positionOf(Param::ampPad)] = 1.0f;
    const auto marlow = cyfrin::encodeEffectPreset(ampPreset);
    const auto jazz = cyfrin::decodeEffectPreset(marlow);
    expect(jazz && jazz->settings == ampPreset.settings, "Marlow amp preset lost its voicing controls");
    const auto incompleteMarlow = marlow.substr(0, marlow.find("amp_pad="));
    expect(!cyfrin::decodeEffectPreset(incompleteMarlow), "Incomplete Marlow preset was accepted");
    expect(!cyfrin::decodeEffectPreset(incompleteMarlow + "amp_pad=0.5\n"), "Fractional Pad switch value was accepted");
    const auto oldMarlow = cyfrin::decodeEffectPreset(marlow.substr(0, marlow.find("amp_notch_frequency=")));
    expect(oldMarlow && oldMarlow->settings == ampPreset.settings, "Version 52 amp preset lost the Marlow settings");
    ampPreset.settings[model] = static_cast<float>(cyfrin::index(cyfrin::AmpModel::alder));
    ampPreset.settings[positionOf(Param::ampNotchFrequency)] = 312.0f;
    ampPreset.settings[positionOf(Param::ampNotch)] = 1.0f;
    const auto alder = cyfrin::encodeEffectPreset(ampPreset);
    const auto acoustic = cyfrin::decodeEffectPreset(alder);
    expect(acoustic && acoustic->settings == ampPreset.settings, "Alder preamp preset lost its notch controls");
    const auto incompleteAlder = alder.substr(0, alder.find("amp_notch="));
    expect(!cyfrin::decodeEffectPreset(incompleteAlder), "Incomplete Alder preset was accepted");
    expect(!cyfrin::decodeEffectPreset(incompleteAlder + "amp_notch=0.5\n"), "Fractional Notch switch value was accepted");
    const auto oldAlder = cyfrin::decodeEffectPreset(alder.substr(0, alder.find("amp_drive_blend=")));
    expect(oldAlder && oldAlder->settings == ampPreset.settings, "Version 53 amp preset lost the Alder settings");
    ampPreset.settings[model] = static_cast<float>(cyfrin::index(cyfrin::AmpModel::trestle));
    ampPreset.settings[positionOf(Param::ampDriveBlend)] = 34.0f;
    ampPreset.settings[positionOf(Param::ampDeep)] = 1.0f;
    const auto trestle = cyfrin::encodeEffectPreset(ampPreset);
    const auto bassAmp = cyfrin::decodeEffectPreset(trestle);
    expect(bassAmp && bassAmp->settings == ampPreset.settings, "Trestle amp preset lost its voicing controls");
    const auto incompleteTrestle = trestle.substr(0, trestle.find("amp_deep="));
    expect(!cyfrin::decodeEffectPreset(incompleteTrestle), "Incomplete Trestle preset was accepted");
    expect(!cyfrin::decodeEffectPreset(incompleteTrestle + "amp_deep=0.5\n"), "Fractional Deep switch value was accepted");
    const auto delay = cyfrin::effectPresetParameters(Effect::delay);
    expect(std::find(delay.begin(), delay.end(), Param::delayDivision) != delay.end(),
           "Delay preset omitted the tempo division");
    const auto bbd = cyfrin::effectPresetParameters(Effect::bucketBrigade);
    expect(std::find(bbd.begin(), bbd.end(), Param::bbdSync) != bbd.end()
           && std::find(bbd.begin(), bbd.end(), Param::bbdDivision) != bbd.end(),
           "Bucket-brigade preset omitted its tempo settings");
    const auto tape = cyfrin::effectPresetParameters(Effect::tapeEcho);
    expect(tape.size() == 8 && tape.back() == Param::tapeDivision, "Tape preset omitted a control or its beat length");
    const std::string legacyCrosswind = "CyfrinEffect 1\nping_pong\nping_pong_time=500\nping_pong_feedback=12\n"
                                        "ping_pong_start=0\nping_pong_mix=17\nping_pong_sync=1\nping_pong_division=0\n";
    const auto ordinaryEcho = cyfrin::decodeEffectPreset(legacyCrosswind);
    const auto pairedEcho = cyfrin::decodeEffectPreset(legacyCrosswind + "ping_pong_pairs=1\n");
    const auto pingPongParams = cyfrin::effectPresetParameters(Effect::pingPong);
    const auto pairPosition = static_cast<std::size_t>(std::ranges::find(pingPongParams, Param::pingPongPairs)
                                                     - pingPongParams.begin());
    expect(pairPosition < pingPongParams.size() && ordinaryEcho && pairedEcho
           && ordinaryEcho->settings[pairPosition] == 0 && pairedEcho->settings[pairPosition] == 1
           && cyfrin::encodeEffectPreset(*ordinaryEcho).find("ping_pong_pairs") == std::string::npos
           && cyfrin::encodeEffectPreset(*pairedEcho).find("ping_pong_pairs=1\n") != std::string::npos,
           "Crosswind presets did not preserve paired repeats or the legacy default");
    const auto dottedQuarter = cyfrin::decodeEffectPreset(legacyCrosswind + "ping_pong_dotted_quarter=1\n");
    const auto dottedQuarterPosition = static_cast<std::size_t>(
        std::ranges::find(pingPongParams, Param::pingPongDottedQuarter) - pingPongParams.begin());
    expect(dottedQuarterPosition < pingPongParams.size() && ordinaryEcho && dottedQuarter
           && ordinaryEcho->settings[dottedQuarterPosition] == 0 && dottedQuarter->settings[dottedQuarterPosition] == 1
           && cyfrin::encodeEffectPreset(*ordinaryEcho).find("ping_pong_dotted_quarter") == std::string::npos
           && cyfrin::encodeEffectPreset(*dottedQuarter).find("ping_pong_dotted_quarter=1\n") != std::string::npos,
           "Crosswind presets did not preserve dotted-quarter sync or the legacy default");

    constexpr std::string_view cabinet = "CyfrinEffect 1\ncabinet\ncab_low_cut=64\ncab_high_cut=7400\n";
    const auto singleMic = cyfrin::decodeEffectPreset(cabinet);
    const auto pairText = std::string(cabinet) + "cab_mic_blend=27\n";
    const auto pair = cyfrin::decodeEffectPreset(pairText);
    const auto inverted = cyfrin::decodeEffectPreset(pairText + "cab_mic_invert=1\n");
    const auto alignment = cyfrin::decodeEffectPreset(pairText + "cab_mic_invert=1\ncab_mic_delay=-2.125\n");
    expect(singleMic && pair && inverted && singleMic->settings[2] == 50.0f && pair->settings[2] == 27.0f
           && pair->settings[3] == 0.0f && inverted->settings[3] == 1.0f,
           "Cabinet presets failed to restore blend or migrate the earlier format");
    expect(!cyfrin::decodeEffectPreset(pairText + "cab_mic_invert=0.5\n"), "Cabinet preset accepted a fractional polarity toggle");
    expect(inverted && alignment && inverted->settings[4] == 0.0f && alignment->settings[4] == -2.125f
           && !cyfrin::decodeEffectPreset(pairText + "cab_mic_delay=-5.001\n"),
           "Cabinet presets failed to migrate or validate the mic delay");
    const auto trimmed = cyfrin::decodeEffectPreset(pairText + "cab_level=-7.25\n");
    expect(alignment && alignment->settings[5] == 0.0f && trimmed && trimmed->settings[5] == -7.25f
           && !cyfrin::decodeEffectPreset(pairText + "cab_level=12.01\n"),
           "Cabinet presets failed to migrate or validate the output level");
    const auto panned = cyfrin::decodeEffectPreset(pairText + "cab_pan=-75\n");
    expect(trimmed && trimmed->settings[6] == 0.0f && panned && panned->settings[6] == -75.0f
           && !cyfrin::decodeEffectPreset(pairText + "cab_pan=101\n"),
           "Cabinet presets failed to migrate or validate stereo pan");

    constexpr std::string_view ember = "CyfrinEffect 1\r\ndrive\r\ndrive_tone=25\r\ndrive_level=-1.3\r\ndrive_gain=62";
    const auto imported = cyfrin::decodeEffectPreset(ember);
    expect(imported && imported->settings[0] == 62.0f && imported->settings[1] == 25.0f,
           "Windows line endings or reordered settings failed to load");
    for (const auto invalid : {
        "CyfrinEffect 2\ndrive\ndrive_gain=36\ndrive_tone=48\ndrive_level=0\n",
        "CyfrinEffect 1\nunknown\ndrive_gain=36\ndrive_tone=48\ndrive_level=0\n",
        "CyfrinEffect 1\ndrive\ndrive_gain=36\ndrive_tone=48\n",
        "CyfrinEffect 1\ndrive\ndrive_gain=36\ndrive_gain=48\ndrive_level=0\n",
        "CyfrinEffect 1\ndrive\ndrive_gain=36\ndrive_tone=48\namp_master=0\n",
        "CyfrinEffect 1\ndrive\ndrive_gain=nan\ndrive_tone=48\ndrive_level=0\n",
        "CyfrinEffect 1\ndrive\ndrive_gain=101\ndrive_tone=48\ndrive_level=0\n",
        "CyfrinEffect 1\ndrive\ndrive_gain=36x\ndrive_tone=48\ndrive_level=0\n",
        "CyfrinEffect 1\ndrive\ndrive_gain=36\ndrive_tone=48\ndrive_level=0\noutput=-3\n",
        "CyfrinEffect 1\nvibe\nvibe_rate=1.6\nvibe_depth=72\nvibe_width=35\nvibe_mode=0.5\n",
        "CyfrinEffect 1\nbucket_brigade\nbbd_time=310\nbbd_feedback=33\nbbd_modulation=18\nbbd_mix=30\nbbd_sync=1\nbbd_division=1.5\n",
        "CyfrinEffect 1\nping_pong\nping_pong_time=365\nping_pong_feedback=52\nping_pong_start=0.5\n"
        "ping_pong_mix=32\nping_pong_sync=0\nping_pong_division=0\n" })
        expect(!cyfrin::decodeEffectPreset(invalid), "Invalid module preset was accepted");
    expect(!cyfrin::decodeEffectPreset(std::string(cyfrin::effectPresetByteLimit + 1, 'x')),
           "Oversized effect preset was accepted");
}
} // namespace

void runEffectPresetTests()
{
    effectPresetFiles();
}
} // namespace cyfrin::test
