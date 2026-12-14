#include "features/presets/ArtistLeadPresets.h"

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

Values rigValues(AmpModel amp, std::span<const Effect> chain,
                 std::initializer_list<std::pair<Param, float>> settings) noexcept
{
    auto values = defaults();
    for (const auto control : effectSwitches)
        values[index(control)] = 0.0f;
    for (const auto effect : chain)
        values[index(effectSwitches[static_cast<std::size_t>(effect)])] = 1.0f;
    values[index(Param::ampModel)] = static_cast<float>(index(amp));
    for (const auto& [control, value] : settings)
        values[index(control)] = value;
    return bounded(values);
}
} // namespace

Preset surfingWithTheAlienPreset() noexcept
{
    static constexpr std::array chain { Effect::wah, Effect::tubeSaturation, Effect::amp, Effect::cabinet,
                                         Effect::detune, Effect::digitalDelay };
    const auto values = rigValues(AmpModel::northwick, chain, {
        { Param::output, -5.9f },
        { Param::wahOn, 0 }, { Param::wahPosition, 54 },
        { Param::tubeSaturationDrive, 64 }, { Param::tubeSaturationTone, 60 }, { Param::tubeSaturationLevel, -2 },
        { Param::ampLead, 1 }, { Param::ampGain, 64 }, { Param::ampBass, -2 }, { Param::ampMiddle, 4.5f },
        { Param::ampTreble, 1.5f }, { Param::ampPresence, 1.8f }, { Param::ampSag, 23 },
        { Param::ampDamping, 45 }, { Param::ampMaster, -7 },
        { Param::cabLowCut, 83 }, { Param::cabHighCut, 7200 },
        { Param::detuneCents, 14 }, { Param::detuneWidth, 52 }, { Param::detuneMix, 19 },
        { Param::digitalDelayTime, 285 }, { Param::digitalDelayFeedback, 17 },
        { Param::digitalDelayDamping, 5900 }, { Param::digitalDelayMix, 11 },
    });
    return { "satriani-surfing-lead", "Surfing with the Alien", "Lead", values, CabinetModel::anvil, chain, satriani };
}

Preset alwaysWithMePreset() noexcept
{
    static constexpr std::array chain { Effect::bluesOverdrive, Effect::amp, Effect::cabinet, Effect::chorus, Effect::delay };
    const auto values = rigValues(AmpModel::vesper, chain, {
        { Param::output, -9.4f },
        { Param::bluesGain, 48 }, { Param::bluesBody, 60 }, { Param::bluesTone, 47 }, { Param::bluesLevel, 2 },
        { Param::ampGain, 58 }, { Param::ampBass, 0 }, { Param::ampMiddle, 2.8f }, { Param::ampTreble, -1.3f },
        { Param::ampPresence, 0.6f }, { Param::ampSag, 29 }, { Param::ampMaster, -4 },
        { Param::cabLowCut, 72 }, { Param::cabHighCut, 6500 },
        { Param::chorusRate, 0.55f }, { Param::chorusDepth, 23 }, { Param::chorusWidth, 78 }, { Param::chorusMix, 12 },
        { Param::delayTime, 352 }, { Param::delayFeedback, 22 }, { Param::delayMix, 18 },
    });
    return { "satriani-always-with-me", "Always with Me, Always with You", "Lead", values, CabinetModel::anvil, chain, satriani };
}

Preset satchBoogiePreset() noexcept
{
    static constexpr std::array chain { Effect::tubeSaturation, Effect::amp, Effect::cabinet, Effect::roomReverb };
    const auto values = rigValues(AmpModel::northwick, chain, {
        { Param::output, -4 },
        { Param::tubeSaturationDrive, 48 }, { Param::tubeSaturationTone, 57 },
        { Param::tubeSaturationLevel, -4 },
        { Param::ampLead, 1 }, { Param::ampGain, 68 }, { Param::ampBass, -1.5f }, { Param::ampMiddle, 3.4f },
        { Param::ampTreble, 1.3f }, { Param::ampPresence, 1.7f }, { Param::ampSag, 18 },
        { Param::ampDamping, 57 }, { Param::ampMaster, -7 },
        { Param::cabLowCut, 86 }, { Param::cabHighCut, 7300 },
        { Param::roomPreDelay, 9 }, { Param::roomDecay, 0.64f }, { Param::roomMix, 8 },
    });
    return { "satriani-satch-boogie", "Satch Boogie", "Main riff", values, CabinetModel::anvil, chain, satriani };
}

Preset loveThingPreset() noexcept
{
    static constexpr std::array chain { Effect::transparentOverdrive, Effect::amp, Effect::cabinet,
                                         Effect::digitalDelay, Effect::plateReverb };
    const auto values = rigValues(AmpModel::northwick, chain, {
        { Param::input, 2 },
        { Param::output, -4.2f },
        { Param::transparentGain, 18 }, { Param::transparentTone, -0.5f },
        { Param::transparentBlend, 83 }, { Param::transparentLevel, 1 },
        { Param::ampGain, 54 }, { Param::ampBass, -0.5f }, { Param::ampMiddle, 4 },
        { Param::ampTreble, -2.7f }, { Param::ampPresence, 0 }, { Param::ampSag, 24 },
        { Param::ampDamping, 48 }, { Param::ampMaster, -4 },
        { Param::cabLowCut, 78 }, { Param::cabHighCut, 7250 },
        { Param::digitalDelayTime, 352 }, { Param::digitalDelayFeedback, 21 },
        { Param::digitalDelayDamping, 5600 }, { Param::digitalDelayMix, 14 },
        { Param::platePreDelay, 22 }, { Param::plateDecay, 2.2f },
        { Param::plateDamping, 5200 }, { Param::plateMix, 14 },
    });
    return { "satriani-love-thing", "Love Thing", "Melody lead", values, CabinetModel::foundry, chain, satriani };
}

Preset cryinPreset() noexcept
{
    static constexpr std::array chain { Effect::compressor, Effect::britishDistortion, Effect::amp, Effect::cabinet,
                                         Effect::delay, Effect::plateReverb };
    const auto values = rigValues(AmpModel::ironwake, chain, {
        { Param::britishDrive, 30 }, { Param::britishTight, 23 },
        { Param::britishTone, 50 }, { Param::britishLevel, -9 },
        { Param::output, -8 },
        { Param::compThreshold, -27 }, { Param::compRatio, 2.6f }, { Param::compAttack, 17 },
        { Param::compRelease, 180 }, { Param::compMakeup, 3 },
        { Param::ampGain, 53 }, { Param::ampBass, -0.4f }, { Param::ampMiddle, 3.2f },
        { Param::ampTreble, -2.9f }, { Param::ampPresence, -0.7f }, { Param::ampSag, 23 },
        { Param::ampTight, 1 }, { Param::ampMaster, -6 },
        { Param::cabLowCut, 82 }, { Param::cabHighCut, 6950 },
        { Param::delayTime, 397 }, { Param::delayFeedback, 22 }, { Param::delayMix, 12 },
        { Param::platePreDelay, 28 }, { Param::plateDecay, 2.7f },
        { Param::plateDamping, 4350 }, { Param::plateMix, 17 },
    });
    return { "satriani-cryin", "Cryin'", "Sustained lead", values, CabinetModel::bramble, chain, satriani };
}

Preset forTheLoveOfGodPreset() noexcept
{
    static constexpr std::array chain { Effect::wah, Effect::britishDistortion, Effect::amp, Effect::cabinet, Effect::detune,
                                         Effect::delay, Effect::reverb };
    const auto values = rigValues(AmpModel::orison, chain, {
        { Param::britishDrive, 43 }, { Param::britishTight, 24 },
        { Param::britishTone, 47 }, { Param::britishLevel, -5 },
        { Param::output, -5.6f },
        { Param::wahOn, 0 }, { Param::wahPosition, 47 },
        { Param::ampGain, 69 }, { Param::ampBass, -0.5f }, { Param::ampMiddle, 3.5f },
        { Param::ampTreble, -1 }, { Param::ampPresence, 0.5f },
        { Param::ampSustain, 67 }, { Param::ampSilk, 1 }, { Param::ampMaster, -5 },
        { Param::cabLowCut, 80 }, { Param::cabHighCut, 6750 },
        { Param::detuneCents, 8 }, { Param::detuneWidth, 90 }, { Param::detuneMix, 25 },
        { Param::delayTime, 420 }, { Param::delayFeedback, 28 }, { Param::delayMix, 22 },
        { Param::reverbDecay, 3.2f }, { Param::reverbDamping, 4600 }, { Param::reverbMix, 18 },
    });
    return { "vai-for-the-love-of-god", "For the Love of God", "Lead", values, CabinetModel::anvil, chain, vai };
}

Preset tenderSurrenderPreset() noexcept
{
    static constexpr std::array chain { Effect::bluesOverdrive, Effect::amp, Effect::cabinet, Effect::plateReverb };
    const auto values = rigValues(AmpModel::juniper, chain, {
        { Param::bluesGain, 46 }, { Param::bluesBody, 55 },
        { Param::bluesTone, 49 }, { Param::bluesLevel, -3 },
        { Param::output, -7.7f },
        { Param::ampGain, 60 }, { Param::ampBass, 1 },
        { Param::ampMiddle, 2.8f }, { Param::ampTreble, -0.6f }, { Param::ampPresence, 0.3f },
        { Param::ampFat, 1 }, { Param::ampBloom, 65 }, { Param::ampSag, 31 }, { Param::ampMaster, -4 },
        { Param::cabLowCut, 75 }, { Param::cabHighCut, 6400 },
        { Param::platePreDelay, 19 }, { Param::plateDecay, 1.85f }, { Param::plateDamping, 4800 }, { Param::plateMix, 16 },
    });
    return { "vai-tender-surrender", "Tender Surrender", "Driven lead", values, CabinetModel::foundry, chain, vai };
}

Preset theAudienceIsListeningPreset() noexcept
{
    static constexpr std::array chain { Effect::hardClipDistortion, Effect::amp, Effect::cabinet, Effect::roomReverb };
    const auto values = rigValues(AmpModel::loxley, chain, {
        { Param::output, -7.8f },
        { Param::hardClipDrive, 54 }, { Param::hardClipFilter, 53 }, { Param::hardClipAsymmetry, 42 },
        { Param::hardClipLevel, -8 }, { Param::ampGain, 56 }, { Param::ampBass, -1.2f },
        { Param::ampMiddle, 2.5f }, { Param::ampTreble, 1.2f }, { Param::ampPresence, 1.6f },
        { Param::ampFocus, 55 }, { Param::ampCascade, 1 }, { Param::ampSag, 17 }, { Param::ampMaster, -8 },
        { Param::cabLowCut, 93 }, { Param::cabHighCut, 7100 },
        { Param::roomPreDelay, 8 }, { Param::roomDecay, 0.7f }, { Param::roomMix, 10 },
    });
    return { "vai-the-audience-is-listening", "The Audience Is Listening", "Main riff", values, CabinetModel::foundry, chain, vai };
}

Preset sweetChildPreset() noexcept
{
    static constexpr std::array chain { Effect::wah, Effect::britishDistortion, Effect::amp, Effect::cabinet,
                                         Effect::plateReverb };
    const auto values = rigValues(AmpModel::loxley, chain, {
        { Param::input, -3 }, { Param::output, -2.7f },
        { Param::wahOn, 0 }, { Param::wahPosition, 48 },
        { Param::britishDrive, 21 }, { Param::britishTight, 19 }, { Param::britishTone, 51 }, { Param::britishLevel, -15 },
        { Param::ampGain, 59 }, { Param::ampBass, -1 }, { Param::ampMiddle, 4 }, { Param::ampTreble, 0.5f },
        { Param::ampPresence, 1 }, { Param::ampSag, 26 }, { Param::ampMaster, -7 },
        { Param::ampFocus, 47 }, { Param::ampCascade, 0 },
        { Param::cabLowCut, 82 }, { Param::cabHighCut, 6250 },
        { Param::platePreDelay, 26 }, { Param::plateDecay, 1.92f }, { Param::plateDamping, 5000 },
        { Param::plateLowCut, 165 }, { Param::plateHighCut, 5400 }, { Param::plateWidth, 85 }, { Param::plateMix, 24 },
    });
    return { "slash-sweet-child-lead", "Sweet Child O' Mine", "Solo", values, CabinetModel::anvil, chain, slash };
}

Preset novemberRainPreset() noexcept
{
    static constexpr std::array chain { Effect::britishDistortion, Effect::amp, Effect::cabinet, Effect::plateReverb };
    const auto values = rigValues(AmpModel::loxley, chain, {
        { Param::britishDrive, 37 }, { Param::britishTight, 20 },
        { Param::britishTone, 49 }, { Param::britishLevel, -13 },
        { Param::input, -1 }, { Param::output, -5.2f },
        { Param::ampGain, 63 }, { Param::ampBass, 0.4f }, { Param::ampMiddle, 4.5f },
        { Param::ampTreble, -1.6f }, { Param::ampPresence, 0.3f }, { Param::ampSag, 28 },
        { Param::ampFocus, 33 }, { Param::ampCascade, 0 }, { Param::ampMaster, -8 },
        { Param::cabLowCut, 75 }, { Param::cabHighCut, 6100 },
        { Param::platePreDelay, 19 }, { Param::plateDecay, 2.25f }, { Param::plateDamping, 4400 }, { Param::plateMix, 14 },
    });
    return { "slash-november-rain", "November Rain", "First solo", values, CabinetModel::anvil, chain, slash };
}

Preset welcomeToTheJunglePreset() noexcept
{
    static constexpr std::array chain { Effect::britishDistortion, Effect::amp, Effect::cabinet, Effect::digitalDelay };
    const auto values = rigValues(AmpModel::loxley, chain, {
        { Param::britishDrive, 40 }, { Param::britishTight, 28 },
        { Param::britishTone, 53 }, { Param::britishLevel, -7 },
        { Param::output, -8.2f },
        { Param::ampGain, 71 }, { Param::ampBass, -1.4f }, { Param::ampMiddle, 3.3f },
        { Param::ampTreble, 1.4f }, { Param::ampPresence, 2.3f }, { Param::ampSag, 19 },
        { Param::ampFocus, 60 }, { Param::ampCascade, 1 }, { Param::ampMaster, -7 },
        { Param::cabLowCut, 88 }, { Param::cabHighCut, 7300 },
        { Param::digitalDelayTime, 318 }, { Param::digitalDelayFeedback, 30 },
        { Param::digitalDelayDamping, 6700 }, { Param::digitalDelayMix, 38 },
    });
    return { "slash-welcome-to-the-jungle", "Welcome to the Jungle", "Intro", values, CabinetModel::foundry, chain, slash };
}

Preset satchBoogieSoloPreset() noexcept
{
    static constexpr std::array chain { Effect::tubeSaturation, Effect::amp, Effect::cabinet, Effect::digitalDelay };
    const auto values = rigValues(AmpModel::northwick, chain, {
        { Param::output, -8.9f },
        { Param::tubeSaturationDrive, 65 }, { Param::tubeSaturationTone, 54 }, { Param::tubeSaturationLevel, -2 },
        { Param::ampLead, 1 }, { Param::ampGain, 67 }, { Param::ampBass, -1.8f }, { Param::ampMiddle, 3.7f },
        { Param::ampTreble, 1 }, { Param::ampPresence, 0.5f }, { Param::ampSag, 20 },
        { Param::ampDamping, 52 }, { Param::ampMaster, -7 },
        { Param::cabLowCut, 84 }, { Param::cabHighCut, 6800 },
        { Param::digitalDelayTime, 228 }, { Param::digitalDelayFeedback, 15 },
        { Param::digitalDelayDamping, 5200 }, { Param::digitalDelayMix, 11 },
    });
    return { "satriani-satch-boogie-solo", "Satch Boogie (Solo)", "Solo", values, CabinetModel::bramble, chain, satriani };
}

Preset theAudienceIsListeningSoloPreset() noexcept
{
    static constexpr std::array chain { Effect::hardClipDistortion, Effect::amp, Effect::cabinet,
                                         Effect::digitalDelay, Effect::plateReverb };
    const auto values = rigValues(AmpModel::loxley, chain, {
        { Param::output, -7.5f },
        { Param::hardClipDrive, 60 }, { Param::hardClipFilter, 49 }, { Param::hardClipAsymmetry, 42 },
        { Param::hardClipLevel, -7 }, { Param::ampGain, 62 }, { Param::ampBass, -1.8f },
        { Param::ampMiddle, 3.7f }, { Param::ampTreble, 0.6f }, { Param::ampPresence, 0.7f },
        { Param::ampFocus, 52 }, { Param::ampCascade, 1 }, { Param::ampSag, 20 }, { Param::ampMaster, -8 },
        { Param::cabLowCut, 91 }, { Param::cabHighCut, 6800 },
        { Param::digitalDelayTime, 225 }, { Param::digitalDelayFeedback, 15 },
        { Param::digitalDelayDamping, 4900 }, { Param::digitalDelayMix, 10 },
        { Param::platePreDelay, 15 }, { Param::plateDecay, 1.37f }, { Param::plateMix, 10 },
    });
    return { "vai-the-audience-is-listening-solo", "The Audience Is Listening (Solo)", "Solo",
             values, CabinetModel::anvil, chain, vai };
}

Preset welcomeToTheJungleSoloPreset() noexcept
{
    static constexpr std::array chain { Effect::britishDistortion, Effect::amp, Effect::cabinet, Effect::digitalDelay, Effect::plateReverb };
    const auto values = rigValues(AmpModel::loxley, chain, {
        { Param::britishDrive, 51 }, { Param::britishTight, 24 },
        { Param::britishTone, 55 }, { Param::britishLevel, -6 },
        { Param::output, -8.2f },
        { Param::ampGain, 69 }, { Param::ampBass, -1.3f }, { Param::ampMiddle, 4.2f },
        { Param::ampTreble, 0.8f }, { Param::ampPresence, 1 }, { Param::ampSag, 22 },
        { Param::ampFocus, 53 }, { Param::ampCascade, 1 }, { Param::ampMaster, -7 },
        { Param::cabLowCut, 85 }, { Param::cabHighCut, 6800 },
        { Param::digitalDelayTime, 248 }, { Param::digitalDelayFeedback, 14 },
        { Param::digitalDelayDamping, 5000 }, { Param::digitalDelayMix, 8 },
        { Param::platePreDelay, 14 }, { Param::plateDecay, 1.26f }, { Param::plateMix, 11 },
    });
    return { "slash-welcome-to-the-jungle-solo", "Welcome to the Jungle (Solo)", "Solo",
             values, CabinetModel::anvil, chain, slash };
}
} // namespace cyfrin
