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
        { Param::wahOn, 0 }, { Param::wahPosition, 54 },
        { Param::tubeSaturationDrive, 42 }, { Param::tubeSaturationTone, 60 }, { Param::tubeSaturationLevel, -6 },
        { Param::ampLead, 1 }, { Param::ampGain, 60 }, { Param::ampBass, -2 }, { Param::ampMiddle, 4.5f },
        { Param::ampTreble, 1.5f }, { Param::ampPresence, 1.8f }, { Param::ampSag, 23 },
        { Param::ampDamping, 45 }, { Param::ampMaster, -7 },
        { Param::cabLowCut, 83 }, { Param::cabHighCut, 7200 },
        { Param::detuneCents, 14 }, { Param::detuneWidth, 52 }, { Param::detuneMix, 19 },
        { Param::digitalDelayTime, 285 }, { Param::digitalDelayFeedback, 17 },
        { Param::digitalDelayDamping, 5900 }, { Param::digitalDelayMix, 11 },
    });
    return { "satriani-surfing-lead", "Surfing with the Alien", "Lead", values, CabinetModel::foundry, chain, satriani };
}

Preset alwaysWithMePreset() noexcept
{
    static constexpr std::array chain { Effect::midBoostOverdrive, Effect::amp, Effect::cabinet, Effect::chorus, Effect::delay };
    const auto values = rigValues(AmpModel::vesper, chain, {
        { Param::output, 0 },
        { Param::midBoostDrive, 16 }, { Param::midBoostFocus, 840 }, { Param::midBoostMids, 4 }, { Param::midBoostLevel, -3 },
        { Param::ampGain, 46 }, { Param::ampBass, 0 }, { Param::ampMiddle, 2.8f }, { Param::ampTreble, -1.3f },
        { Param::ampPresence, 0.6f }, { Param::ampSag, 29 }, { Param::ampMaster, -4 },
        { Param::cabLowCut, 72 }, { Param::cabHighCut, 6500 },
        { Param::chorusRate, 0.55f }, { Param::chorusDepth, 23 }, { Param::chorusWidth, 78 }, { Param::chorusMix, 12 },
        { Param::delayTime, 352 }, { Param::delayFeedback, 22 }, { Param::delayMix, 18 },
    });
    return { "satriani-always-with-me", "Always with Me, Always with You", "Lead", values, CabinetModel::foundry, chain, satriani };
}

Preset satchBoogiePreset() noexcept
{
    static constexpr std::array chain { Effect::amp, Effect::cabinet, Effect::roomReverb };
    const auto values = rigValues(AmpModel::northwick, chain, {
        { Param::ampLead, 1 }, { Param::ampGain, 66 }, { Param::ampBass, -1.5f }, { Param::ampMiddle, 3.4f },
        { Param::ampTreble, 1.3f }, { Param::ampPresence, 1.7f }, { Param::ampSag, 18 },
        { Param::ampDamping, 57 }, { Param::ampMaster, -7 },
        { Param::cabLowCut, 86 }, { Param::cabHighCut, 7300 },
        { Param::roomPreDelay, 9 }, { Param::roomDecay, 0.64f }, { Param::roomMix, 8 },
    });
    return { "satriani-satch-boogie", "Satch Boogie", "Main riff", values, CabinetModel::anvil, chain, satriani };
}

Preset forTheLoveOfGodPreset() noexcept
{
    static constexpr std::array chain { Effect::wah, Effect::amp, Effect::cabinet, Effect::detune,
                                         Effect::delay, Effect::reverb };
    const auto values = rigValues(AmpModel::orison, chain, {
        { Param::output, -2 },
        { Param::wahOn, 0 }, { Param::wahPosition, 47 },
        { Param::ampGain, 64 }, { Param::ampBass, -0.5f }, { Param::ampMiddle, 3.5f },
        { Param::ampTreble, -1 }, { Param::ampPresence, 0.5f },
        { Param::ampSustain, 67 }, { Param::ampSilk, 1 }, { Param::ampMaster, -5 },
        { Param::cabLowCut, 80 }, { Param::cabHighCut, 6750 },
        { Param::detuneCents, 8 }, { Param::detuneWidth, 90 }, { Param::detuneMix, 25 },
        { Param::delayTime, 420 }, { Param::delayFeedback, 28 }, { Param::delayMix, 22 },
        { Param::reverbDecay, 3.2f }, { Param::reverbDamping, 4600 }, { Param::reverbMix, 18 },
    });
    return { "vai-for-the-love-of-god", "For the Love of God", "Lead", values, CabinetModel::foundry, chain, vai };
}

Preset tenderSurrenderPreset() noexcept
{
    static constexpr std::array chain { Effect::transparentOverdrive, Effect::amp, Effect::cabinet, Effect::plateReverb };
    const auto values = rigValues(AmpModel::juniper, chain, {
        { Param::output, -2 },
        { Param::transparentGain, 13 }, { Param::transparentTone, -1.2f }, { Param::transparentBlend, 76 },
        { Param::transparentLevel, -2 }, { Param::ampGain, 53 }, { Param::ampBass, 1 },
        { Param::ampMiddle, 2.8f }, { Param::ampTreble, -0.6f }, { Param::ampPresence, 0.3f },
        { Param::ampFat, 1 }, { Param::ampBloom, 65 }, { Param::ampSag, 31 }, { Param::ampMaster, -4 },
        { Param::cabLowCut, 75 }, { Param::cabHighCut, 6400 },
        { Param::platePreDelay, 19 }, { Param::plateDecay, 1.85f }, { Param::plateDamping, 4800 }, { Param::plateMix, 16 },
    });
    return { "vai-tender-surrender", "Tender Surrender", "Driven lead", values, CabinetModel::anvil, chain, vai };
}

Preset theAudienceIsListeningPreset() noexcept
{
    static constexpr std::array chain { Effect::hardClipDistortion, Effect::amp, Effect::cabinet, Effect::roomReverb };
    const auto values = rigValues(AmpModel::loxley, chain, {
        { Param::output, -6 },
        { Param::hardClipDrive, 27 }, { Param::hardClipFilter, 53 }, { Param::hardClipAsymmetry, 42 },
        { Param::hardClipLevel, -10 }, { Param::ampGain, 55 }, { Param::ampBass, -1.2f },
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
        { Param::output, -8 },
        { Param::wahOn, 0 }, { Param::wahPosition, 48 },
        { Param::britishDrive, 37 }, { Param::britishTight, 19 }, { Param::britishTone, 56 }, { Param::britishLevel, -10 },
        { Param::ampGain, 72 }, { Param::ampBass, -1 }, { Param::ampMiddle, 4 }, { Param::ampTreble, 0.5f },
        { Param::ampPresence, 1 }, { Param::ampSag, 26 }, { Param::ampMaster, -7 },
        { Param::ampFocus, 53 }, { Param::ampCascade, 1 },
        { Param::cabLowCut, 82 }, { Param::cabHighCut, 6800 },
        { Param::platePreDelay, 26 }, { Param::plateDecay, 1.92f }, { Param::plateDamping, 5000 },
        { Param::plateLowCut, 165 }, { Param::plateHighCut, 5400 }, { Param::plateWidth, 85 }, { Param::plateMix, 24 },
    });
    return { "slash-sweet-child-lead", "Sweet Child O' Mine", "Solo", values, CabinetModel::foundry, chain, slash };
}

Preset novemberRainPreset() noexcept
{
    static constexpr std::array chain { Effect::amp, Effect::cabinet, Effect::plateReverb };
    const auto values = rigValues(AmpModel::loxley, chain, {
        { Param::output, -6 },
        { Param::ampGain, 65 }, { Param::ampBass, 0.4f }, { Param::ampMiddle, 4.5f },
        { Param::ampTreble, -1.6f }, { Param::ampPresence, 0.3f }, { Param::ampSag, 28 },
        { Param::ampFocus, 33 }, { Param::ampCascade, 1 }, { Param::ampMaster, -8 },
        { Param::cabLowCut, 75 }, { Param::cabHighCut, 6100 },
        { Param::platePreDelay, 19 }, { Param::plateDecay, 2.25f }, { Param::plateDamping, 4400 }, { Param::plateMix, 14 },
    });
    return { "slash-november-rain", "November Rain", "First solo", values, CabinetModel::foundry, chain, slash };
}

Preset welcomeToTheJunglePreset() noexcept
{
    static constexpr std::array chain { Effect::amp, Effect::cabinet, Effect::digitalDelay };
    const auto values = rigValues(AmpModel::loxley, chain, {
        { Param::output, -6.5f },
        { Param::ampGain, 69 }, { Param::ampBass, -1.4f }, { Param::ampMiddle, 3.3f },
        { Param::ampTreble, 1.4f }, { Param::ampPresence, 2.3f }, { Param::ampSag, 19 },
        { Param::ampFocus, 60 }, { Param::ampCascade, 1 }, { Param::ampMaster, -7 },
        { Param::cabLowCut, 88 }, { Param::cabHighCut, 7300 },
        { Param::digitalDelayTime, 318 }, { Param::digitalDelayFeedback, 30 },
        { Param::digitalDelayDamping, 6700 }, { Param::digitalDelayMix, 38 },
    });
    return { "slash-welcome-to-the-jungle", "Welcome to the Jungle", "Intro", values, CabinetModel::foundry, chain, slash };
}
} // namespace cyfrin
