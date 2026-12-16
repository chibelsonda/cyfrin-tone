#include "features/presets/ArtistLeadPresets.h"
#include "features/presets/NoiseControlPresets.h"

#include "features/amplifiers/AmpModel.h"

#include <initializer_list>
#include <utility>

namespace cyfrin
{
namespace
{
constexpr auto satriani = "Joe Satriani";
constexpr auto vai = "Steve Vai";
constexpr auto slash = "Slash";

/// Enable each listed device and apply the input gate voicing before any song-specific overrides.
Values rigValues(AmpModel amp, std::span<const Effect> chain,
                 std::initializer_list<std::pair<Param, float>> settings) noexcept
{
    auto values = defaults();
    for (const auto control : effectSwitches)
        values[index(control)] = 0.0f;
    for (const auto effect : chain)
        values[index(effectSwitches[static_cast<std::size_t>(effect)])] = 1.0f;
    if (!chain.empty() && chain.front() == Effect::softGate)
        enablePresetInputGate(values);
    values[index(Param::ampModel)] = static_cast<float>(index(amp));
    for (const auto& [control, value] : settings)
        values[index(control)] = value;
    return bounded(values);
}
} // namespace

Preset surfingWithTheAlienPreset() noexcept
{
    static constexpr std::array chain { Effect::softGate, Effect::wah, Effect::hardClipDistortion, Effect::amp,
                                         Effect::cabinet, Effect::detune, Effect::digitalDelay };
    // Use a clipped pedal into a clean-style amp and a close condenser. The detune approximates the outboard effect.
    const auto values = rigValues(AmpModel::sterling, chain, {
        { Param::output, 0.5f },
        { Param::wahOn, 0 }, { Param::wahPosition, 54 },
        { Param::ampGain, 41 }, { Param::ampBass, -2 }, { Param::ampMiddle, 2.3f },
        { Param::ampTreble, 0.2f }, { Param::ampPresence, 0.8f }, { Param::ampSag, 17 },
        { Param::ampMaster, -7 },
        { Param::cabLowCut, 84 }, { Param::cabHighCut, 7400 },
        { Param::detuneCents, 12 }, { Param::detuneWidth, 66 }, { Param::detuneMix, 23 },
        { Param::digitalDelayTime, 281 }, { Param::digitalDelayFeedback, 17 },
        { Param::digitalDelayDamping, 5900 }, { Param::digitalDelayMix, 9 },
        { Param::hardClipDrive, 31 }, { Param::hardClipFilter, 53 }, { Param::hardClipAsymmetry, 37 },
        { Param::hardClipLevel, -2 }, { Param::ampBright, 1 }, { Param::softGateThreshold, -72 },
        { Param::softGateRange, 10 },
    });
    return { "satriani-surfing-lead", "Surfing with the Alien", "Lead", values, CabinetModel::anvil, chain, satriani, false,
             CabinetMicrophone::folioC1OnAxis };
}

Preset alwaysWithMePreset() noexcept
{
    static constexpr std::array chain { Effect::bluesOverdrive, Effect::amp, Effect::cabinet, Effect::chorus,
                                         Effect::digitalDelay, Effect::plateReverb };
    // Keep the foreground melody driven and leave room for the dry arpeggio accompaniment.
    const auto values = rigValues(AmpModel::vesper, chain, {
        { Param::output, -9.0f },
        { Param::bluesGain, 53 }, { Param::bluesBody, 57 }, { Param::bluesTone, 49 }, { Param::bluesLevel, 1 },
        { Param::ampGain, 55 }, { Param::ampBass, 0 }, { Param::ampMiddle, 3.1f }, { Param::ampTreble, -0.5f },
        { Param::ampPresence, 0.6f }, { Param::ampSag, 29 }, { Param::ampMaster, -4 },
        { Param::cabLowCut, 74 }, { Param::cabHighCut, 6600 },
        { Param::chorusRate, 0.43f }, { Param::chorusDepth, 16 }, { Param::chorusWidth, 72 }, { Param::chorusMix, 9 },
        { Param::digitalDelayTime, 355 }, { Param::digitalDelayFeedback, 22 },
        { Param::digitalDelayDamping, 4850 }, { Param::digitalDelayMix, 17 }, { Param::platePreDelay, 21 },
        { Param::plateDecay, 1.65f }, { Param::plateDamping, 4550 }, { Param::plateMix, 10 },
    });
    return { "satriani-always-with-me", "Always with Me, Always with You", "Lead", values, CabinetModel::anvil, chain, satriani, false,
             CabinetMicrophone::weftR1 };
}

Preset satchBoogiePreset() noexcept
{
    static constexpr std::array chain { Effect::softGate, Effect::hardClipDistortion, Effect::amp, Effect::cabinet,
                                         Effect::roomReverb };
    const auto values = rigValues(AmpModel::northwick, chain, {
        { Param::output, -2.7f },
        { Param::ampLead, 1 }, { Param::ampGain, 62 }, { Param::ampBass, -1.5f }, { Param::ampMiddle, 3.2f },
        { Param::ampTreble, 1.3f }, { Param::ampPresence, 1.7f }, { Param::ampSag, 16 },
        { Param::ampDamping, 63 }, { Param::ampMaster, -7 },
        { Param::cabLowCut, 100 }, { Param::cabHighCut, 7500 },
        { Param::roomPreDelay, 9 }, { Param::roomDecay, 0.58f }, { Param::roomMix, 7 },
        { Param::hardClipDrive, 17 }, { Param::hardClipFilter, 53 }, { Param::hardClipAsymmetry, 34 },
        { Param::hardClipLevel, -9 },
    });
    return { "satriani-satch-boogie", "Satch Boogie", "Main riff", values, CabinetModel::foundry, chain, satriani, false,
             CabinetMicrophone::coilD1EdgeAt25cm };
}

Preset loveThingPreset() noexcept
{
    static constexpr std::array chain { Effect::transparentOverdrive, Effect::amp, Effect::cabinet,
                                         Effect::digitalDelay, Effect::plateReverb };
    const auto values = rigValues(AmpModel::northwick, chain, {
        { Param::input, -1 }, { Param::output, 2.8f },
        { Param::transparentGain, 19 }, { Param::transparentTone, -1.2f },
        { Param::transparentBlend, 70 }, { Param::transparentLevel, 0 },
        { Param::ampGain, 53 }, { Param::ampBass, -0.5f }, { Param::ampMiddle, 3.7f },
        { Param::ampTreble, -2.1f }, { Param::ampPresence, 0 }, { Param::ampSag, 20 },
        { Param::ampDamping, 48 }, { Param::ampMaster, -4 },
        { Param::cabLowCut, 78 }, { Param::cabHighCut, 6700 },
        { Param::digitalDelayTime, 337 }, { Param::digitalDelayFeedback, 17 },
        { Param::digitalDelayDamping, 4900 }, { Param::digitalDelayMix, 12 },
        { Param::platePreDelay, 22 }, { Param::plateDecay, 1.75f },
        { Param::plateDamping, 5200 }, { Param::plateMix, 12 },
    });
    return { "satriani-love-thing", "Love Thing", "Melody lead", values, CabinetModel::foundry, chain, satriani, false,
             CabinetMicrophone::coilD1At25cm };
}

Preset cryinPreset() noexcept
{
    static constexpr std::array chain { Effect::compressor, Effect::britishDistortion, Effect::amp, Effect::cabinet,
                                         Effect::digitalDelay, Effect::plateReverb };
    // Use the pedal and slow compressor for the rack-like sustain, with a clean platform behind them.
    const auto values = rigValues(AmpModel::sterling, chain, {
        { Param::britishDrive, 28 }, { Param::britishTight, 22 },
        { Param::britishTone, 42 }, { Param::britishLevel, -5 },
        { Param::output, 1.7f },
        { Param::compThreshold, -28 }, { Param::compRatio, 1.6f }, { Param::compAttack, 21 },
        { Param::compRelease, 240 }, { Param::compMakeup, 1 },
        { Param::ampGain, 47 }, { Param::ampBass, -0.5f }, { Param::ampMiddle, 4.0f },
        { Param::ampTreble, -2.3f }, { Param::ampPresence, 0.5f }, { Param::ampSag, 22 },
        { Param::ampMaster, -6 },
        { Param::cabLowCut, 81 }, { Param::cabHighCut, 6100 },
        { Param::platePreDelay, 27 }, { Param::plateDecay, 2.45f },
        { Param::plateDamping, 4350 }, { Param::plateMix, 16 },
        { Param::digitalDelayTime, 401 }, { Param::digitalDelayFeedback, 19 },
        { Param::digitalDelayDamping, 4700 }, { Param::digitalDelayMix, 14 },
    });
    return { "satriani-cryin", "Cryin'", "Sustained lead", values, CabinetModel::bramble, chain, satriani, false,
             CabinetMicrophone::folioC1 };
}

Preset forTheLoveOfGodPreset() noexcept
{
    static constexpr std::array chain { Effect::wah, Effect::britishDistortion, Effect::amp, Effect::cabinet,
                                         Effect::detune, Effect::digitalDelay, Effect::reverb };
    const auto values = rigValues(AmpModel::orison, chain, {
        { Param::britishDrive, 26 }, { Param::britishTight, 24 },
        { Param::britishTone, 49 }, { Param::britishLevel, -10 },
        { Param::output, -4.7f },
        { Param::wahOn, 0 }, { Param::wahPosition, 47 },
        { Param::ampGain, 57 }, { Param::ampBass, -0.5f }, { Param::ampMiddle, 4.0f },
        { Param::ampTreble, -1 }, { Param::ampPresence, 0.5f },
        { Param::ampSustain, 61 }, { Param::ampSilk, 1 }, { Param::ampMaster, -5 },
        { Param::cabLowCut, 85 }, { Param::cabHighCut, 6650 },
        { Param::detuneCents, 7 }, { Param::detuneWidth, 83 }, { Param::detuneMix, 17 },
        { Param::reverbDecay, 3.0f }, { Param::reverbDamping, 4850 }, { Param::reverbMix, 18 },
        { Param::digitalDelayTime, 428 }, { Param::digitalDelayFeedback, 25 },
        { Param::digitalDelayDamping, 5100 }, { Param::digitalDelayMix, 20 },
    });
    return { "vai-for-the-love-of-god", "For the Love of God", "Lead", values, CabinetModel::anvil, chain, vai, false,
             CabinetMicrophone::weftR1 };
}

Preset tenderSurrenderPreset() noexcept
{
    static constexpr std::array chain { Effect::bluesOverdrive, Effect::amp, Effect::cabinet, Effect::plateReverb };
    const auto values = rigValues(AmpModel::juniper, chain, {
        { Param::bluesGain, 22 }, { Param::bluesBody, 51 },
        { Param::bluesTone, 52 }, { Param::bluesLevel, -7 },
        { Param::output, -3.4f },
        { Param::ampGain, 49 }, { Param::ampBass, 0.5f },
        { Param::ampMiddle, 3.0f }, { Param::ampTreble, -0.6f }, { Param::ampPresence, 0.3f },
        { Param::ampFat, 1 }, { Param::ampBloom, 58 }, { Param::ampSag, 26 }, { Param::ampMaster, -4 },
        { Param::cabLowCut, 78 }, { Param::cabHighCut, 6900 },
        { Param::platePreDelay, 18 }, { Param::plateDecay, 1.53f }, { Param::plateDamping, 4800 }, { Param::plateMix, 12 },
    });
    return { "vai-tender-surrender", "Tender Surrender", "Driven lead", values, CabinetModel::foundry, chain, vai, false,
             CabinetMicrophone::coilD1 };
}

Preset theAudienceIsListeningPreset() noexcept
{
    static constexpr std::array chain { Effect::hardClipDistortion, Effect::amp, Effect::cabinet, Effect::roomReverb };
    const auto values = rigValues(AmpModel::fieldnote, chain, {
        { Param::input, -2 }, { Param::output, -1.0f },
        { Param::hardClipDrive, 17 }, { Param::hardClipFilter, 53 }, { Param::hardClipAsymmetry, 30 },
        { Param::hardClipLevel, -5 }, { Param::ampGain, 59 }, { Param::ampBass, -1 },
        { Param::ampMiddle, 2.2f }, { Param::ampTreble, 0.7f }, { Param::ampPresence, 1.2f },
        { Param::ampSag, 15 }, { Param::ampMaster, -8 },
        { Param::cabLowCut, 98 }, { Param::cabHighCut, 7350 },
        { Param::roomPreDelay, 8 }, { Param::roomDecay, 0.56f }, { Param::roomMix, 8 },
        { Param::ampBias, 48 },
    });
    return { "vai-the-audience-is-listening", "The Audience Is Listening", "Main riff", values, CabinetModel::bramble, chain, vai, false,
             CabinetMicrophone::coilD1OnAxis };
}

Preset sweetChildPreset() noexcept
{
    static constexpr std::array chain { Effect::wah, Effect::britishDistortion, Effect::amp, Effect::cabinet,
                                         Effect::plateReverb };
    // Cascade supplies the amp sustain while the pedal send leaves room for pick attack.
    const auto values = rigValues(AmpModel::loxley, chain, {
        { Param::input, -3 }, { Param::output, -5.1f },
        { Param::wahOn, 0 }, { Param::wahPosition, 48 },
        { Param::britishDrive, 22 }, { Param::britishTight, 19 }, { Param::britishTone, 51 }, { Param::britishLevel, -14 },
        { Param::ampGain, 54 }, { Param::ampBass, -1 }, { Param::ampMiddle, 4.5f }, { Param::ampTreble, 0.3f },
        { Param::ampPresence, 1 }, { Param::ampSag, 26 }, { Param::ampMaster, -7 },
        { Param::ampFocus, 35 }, { Param::ampCascade, 1 },
        { Param::cabLowCut, 82 }, { Param::cabHighCut, 6750 },
        { Param::platePreDelay, 29 }, { Param::plateDecay, 2.43f }, { Param::plateDamping, 4900 },
        { Param::plateLowCut, 145 }, { Param::plateHighCut, 5750 }, { Param::plateWidth, 90 }, { Param::plateMix, 31 },
    });
    return { "slash-sweet-child-lead", "Sweet Child O' Mine", "Solo", values, CabinetModel::anvil, chain, slash, false,
             CabinetMicrophone::coilD1, Effect::wah };
}

Preset novemberRainPreset() noexcept
{
    static constexpr std::array chain { Effect::amp, Effect::cabinet, Effect::plateReverb };
    // The first solo is amp-driven; the plate supplies a controllable studio-style return.
    const auto values = rigValues(AmpModel::loxley, chain, {
        { Param::input, -1 }, { Param::output, -5.9f },
        { Param::ampGain, 68 }, { Param::ampBass, 0.0f }, { Param::ampMiddle, 4.0f },
        { Param::ampTreble, -3.4f }, { Param::ampPresence, -0.8f }, { Param::ampSag, 27 },
        { Param::ampFocus, 27 }, { Param::ampCascade, 1 }, { Param::ampMaster, -8 },
        { Param::cabLowCut, 78 }, { Param::cabHighCut, 5650 },
        { Param::platePreDelay, 28 }, { Param::plateDecay, 2.45f }, { Param::plateDamping, 4100 }, { Param::plateMix, 19 },
    });
    return { "slash-november-rain", "November Rain", "First solo", values, CabinetModel::anvil, chain, slash, false,
             CabinetMicrophone::weftR1 };
}

Preset welcomeToTheJunglePreset() noexcept
{
    static constexpr std::array chain { Effect::softGate, Effect::britishDistortion, Effect::amp, Effect::cabinet,
                                         Effect::digitalDelay };
    // The published intro repeat is 318 ms; Daymark feedback and mix use the app's own gain scale.
    const auto values = rigValues(AmpModel::loxley, chain, {
        { Param::britishDrive, 17 }, { Param::britishTight, 28 },
        { Param::britishTone, 53 }, { Param::britishLevel, -14 },
        { Param::output, -4.8f },
        { Param::ampGain, 61 }, { Param::ampBass, -1.4f }, { Param::ampMiddle, 3.5f },
        { Param::ampTreble, 1.4f }, { Param::ampPresence, 2.3f }, { Param::ampSag, 17 },
        { Param::ampFocus, 40 }, { Param::ampCascade, 0 }, { Param::ampMaster, -7 },
        { Param::cabLowCut, 96 }, { Param::cabHighCut, 7250 },
        { Param::digitalDelayTime, 318 }, { Param::digitalDelayFeedback, 30 },
        { Param::digitalDelayDamping, 7100 }, { Param::digitalDelayMix, 42 },
    });
    return { "slash-welcome-to-the-jungle", "Welcome to the Jungle", "Intro", values, CabinetModel::foundry, chain, slash, false,
             CabinetMicrophone::coilD1OnAxis };
}

Preset satchBoogieSoloPreset() noexcept
{
    static constexpr std::array chain { Effect::hardClipDistortion, Effect::amp, Effect::cabinet,
                                         Effect::digitalDelay };
    const auto values = rigValues(AmpModel::northwick, chain, {
        { Param::output, -5.5f },
        { Param::ampLead, 1 }, { Param::ampGain, 62 }, { Param::ampBass, -1.8f }, { Param::ampMiddle, 4.0f },
        { Param::ampTreble, 1 }, { Param::ampPresence, 0.5f }, { Param::ampSag, 20 },
        { Param::ampDamping, 52 }, { Param::ampMaster, -7 },
        { Param::cabLowCut, 88 }, { Param::cabHighCut, 6850 },
        { Param::digitalDelayTime, 231 }, { Param::digitalDelayFeedback, 14 },
        { Param::digitalDelayDamping, 4950 }, { Param::digitalDelayMix, 10 },
        { Param::hardClipDrive, 19 }, { Param::hardClipFilter, 47 }, { Param::hardClipAsymmetry, 35 },
        { Param::hardClipLevel, -9 },
    });
    return { "satriani-satch-boogie-solo", "Satch Boogie (Solo)", "Solo", values, CabinetModel::foundry, chain, satriani, false,
             CabinetMicrophone::coilD1OnAxis };
}

Preset theAudienceIsListeningSoloPreset() noexcept
{
    static constexpr std::array chain { Effect::hardClipDistortion, Effect::amp, Effect::cabinet,
                                         Effect::digitalDelay, Effect::plateReverb };
    const auto values = rigValues(AmpModel::loxley, chain, {
        { Param::input, -2 }, { Param::output, -1.4f },
        { Param::hardClipDrive, 15 }, { Param::hardClipFilter, 48 }, { Param::hardClipAsymmetry, 30 },
        { Param::hardClipLevel, -11 }, { Param::ampGain, 57 }, { Param::ampBass, -1.8f },
        { Param::ampMiddle, 4.0f }, { Param::ampTreble, 0.6f }, { Param::ampPresence, 0.7f },
        { Param::ampFocus, 40 }, { Param::ampCascade, 0 }, { Param::ampSag, 20 }, { Param::ampMaster, -8 },
        { Param::cabLowCut, 91 }, { Param::cabHighCut, 7050 },
        { Param::digitalDelayTime, 246 }, { Param::digitalDelayFeedback, 16 },
        { Param::digitalDelayDamping, 5300 }, { Param::digitalDelayMix, 11 },
        { Param::platePreDelay, 15 }, { Param::plateDecay, 1.48f }, { Param::plateMix, 11 },
    });
    return { "vai-the-audience-is-listening-solo", "The Audience Is Listening (Solo)", "Solo",
             values, CabinetModel::anvil, chain, vai, false,
             CabinetMicrophone::coilD1 };
}

Preset welcomeToTheJungleSoloPreset() noexcept
{
    static constexpr std::array chain { Effect::softGate, Effect::britishDistortion, Effect::amp, Effect::cabinet,
                                         Effect::roomReverb };
    const auto values = rigValues(AmpModel::loxley, chain, {
        { Param::britishDrive, 22 }, { Param::britishTight, 24 },
        { Param::britishTone, 52 }, { Param::britishLevel, -14 },
        { Param::input, -2 }, { Param::output, -7.0f },
        { Param::ampGain, 62 }, { Param::ampBass, -1.3f }, { Param::ampMiddle, 4.3f },
        { Param::ampTreble, 0.6f }, { Param::ampPresence, 1 }, { Param::ampSag, 22 },
        { Param::ampFocus, 35 }, { Param::ampCascade, 0 }, { Param::ampMaster, -7 },
        { Param::cabLowCut, 92 }, { Param::cabHighCut, 6800 },
        { Param::roomPreDelay, 8 }, { Param::roomDecay, 0.73f }, { Param::roomDamping, 5400 },
        { Param::roomMix, 7 },
    });
    return { "slash-welcome-to-the-jungle-solo", "Welcome to the Jungle (Solo)", "Solo",
             values, CabinetModel::anvil, chain, slash, false,
             CabinetMicrophone::coilD1OnAxis };
}
} // namespace cyfrin
