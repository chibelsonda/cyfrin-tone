#include "apps/plugin/Processor.h"
#include "features/analyzer/ToneRigRanking.h"
#include "features/cabinets/CabinetGeometry.h"
#include "features/effects/pitch/DiatonicHarmony.h"
#include "features/looper/LooperFootswitch.h"
#include "features/looper/PerformanceLooper.h"
#include "features/midi/MidiPresetPrograms.h"
#include "features/recorder/Recorder.h"
#include "features/recorder/ProjectPlayback.h"
#include "features/recorder/PortableRigAssets.h"
#include "features/recorder/TakeReamp.h"
#include "features/practice/PracticeSession.h"
#include "infrastructure/devices/AudioFilePlayer.h"

#include "features/effects/delay/DelayTiming.h"
#include "features/presets/EffectPreset.h"
#include "features/presets/PresetFiles.h"
#include "features/presets/RigAssetPreparation.h"
#include "ui/screens/Editor.h"

#include <algorithm>
#include <cmath>
#include <span>

namespace cyfrin
{
namespace
{
/// Mark a standalone Live recall while the message thread publishes its controls and route.
class PresetRenderUpdate
{
public:
    /// Begin a revision only for recalls made while Live is open.
    explicit PresetRenderUpdate(std::atomic<unsigned>& counter, bool live) noexcept : revision(live ? &counter : nullptr)
    {
        if (revision != nullptr)
            revision->fetch_add(1, std::memory_order_acq_rel);
    }

    /// Release the complete recall to the audio callback.
    ~PresetRenderUpdate()
    {
        if (revision != nullptr)
            revision->fetch_add(1, std::memory_order_release);
    }

    PresetRenderUpdate(const PresetRenderUpdate&) = delete;
    PresetRenderUpdate& operator=(const PresetRenderUpdate&) = delete;

private:
    std::atomic<unsigned>* revision;
};

constexpr int cabinetModelVersion = 55;
constexpr int cabinetMicrophoneVersion = 56;
constexpr int cabinetBlendVersion = 57;
constexpr int cabinetPolarityVersion = 58;
constexpr int cabinetDelayVersion = 59;
constexpr int cabinetLevelVersion = 60;
constexpr int cabinetPanVersion = 61;
constexpr int cabinetConvolutionVersion = 62;
constexpr int expandedCabinetMicrophoneVersion = 63;
constexpr int cabinetOverrideVersion = 64;
constexpr int captureCalibrationVersion = 65;
constexpr int transparentOverdriveVersion = 66;
constexpr int bluesOverdriveVersion = 67;
constexpr int midBoostOverdriveVersion = 68;
constexpr int britishDistortionVersion = 69;
constexpr int hardClipDistortionVersion = 70;
constexpr int modernDistortionVersion = 71;
constexpr int metalDistortionVersion = 72;
constexpr int siliconFuzzVersion = 73;
constexpr int germaniumFuzzVersion = 74;
constexpr int octaveFuzzVersion = 75;
constexpr int tubeSaturationVersion = 76;
constexpr int tapeSaturationVersion = 77;
constexpr int cleanCrunchVersion = 78;
constexpr int opticalCompressorVersion = 79;
constexpr int fetCompressorVersion = 80;
constexpr int guitarSustainerVersion = 81;
constexpr int noiseSuppressorVersion = 82;
constexpr int volumePedalVersion = 83;
constexpr int expanderVersion = 84;
constexpr int limiterVersion = 85;
constexpr int cleanBoostVersion = 86;
constexpr int analogChorusVersion = 87;
constexpr int dimensionChorusVersion = 88;
constexpr int throughZeroFlangerVersion = 89;
constexpr int multiStagePhaserVersion = 90;
constexpr int digitalDelayVersion = 91;
constexpr int toneStackEqVersion = 92;
constexpr int octaverVersion = 93;
constexpr int pitchShifterVersion = 94;
constexpr int detuneVersion = 95;
constexpr int harmonizerVersion = 96;
constexpr int expressionPitchVersion = 97;
constexpr int polyphonicPitchVersion = 98;
constexpr int freezeVersion = 99;
constexpr int swellVersion = 100;
constexpr int feedbackSimulatorVersion = 101;
constexpr int guitarSynthVersion = 102;
constexpr int stereoWidthVersion = 103;
constexpr int phaseInverterVersion = 104;
constexpr int branchMixerVersion = 105;
constexpr int abyVersion = 106;
constexpr int stereoBalanceVersion = 107;
constexpr int noiseControlVersion = 108;
constexpr int a2SizeVersion = 109;
constexpr int driveOversamplingVersion = 110;
constexpr int ampOversamplingVersion = 111;
constexpr int selectableDriveOversamplingVersion = 112;
constexpr int cabinetRoomVersion = 113;
constexpr int cabinetMicPositionVersion = 114;
constexpr int redvaleChannelVersion = 115;
constexpr int pingPongPairsVersion = 116;
constexpr int redvaleDriveVersion = 117;
constexpr int redvaleChorusVersion = 118;
constexpr int pingPongDottedQuarterVersion = 119;
constexpr int redvaleChorusWideVersion = 120;
constexpr int pathGraphVersion = 121;
constexpr int stateVersion = pathGraphVersion;

constexpr std::array recentRackAdditions {
    std::pair { Effect::transparentOverdrive, transparentOverdriveVersion },
    std::pair { Effect::bluesOverdrive, bluesOverdriveVersion },
    std::pair { Effect::midBoostOverdrive, midBoostOverdriveVersion },
    std::pair { Effect::britishDistortion, britishDistortionVersion },
    std::pair { Effect::hardClipDistortion, hardClipDistortionVersion },
    std::pair { Effect::modernDistortion, modernDistortionVersion },
    std::pair { Effect::metalDistortion, metalDistortionVersion },
    std::pair { Effect::siliconFuzz, siliconFuzzVersion },
    std::pair { Effect::germaniumFuzz, germaniumFuzzVersion },
    std::pair { Effect::octaveFuzz, octaveFuzzVersion },
    std::pair { Effect::tubeSaturation, tubeSaturationVersion },
    std::pair { Effect::tapeSaturation, tapeSaturationVersion },
    std::pair { Effect::cleanCrunch, cleanCrunchVersion },
    std::pair { Effect::opticalCompressor, opticalCompressorVersion },
    std::pair { Effect::fetCompressor, fetCompressorVersion },
    std::pair { Effect::guitarSustainer, guitarSustainerVersion },
    std::pair { Effect::noiseSuppressor, noiseSuppressorVersion },
    std::pair { Effect::volumePedal, volumePedalVersion },
    std::pair { Effect::expander, expanderVersion },
    std::pair { Effect::limiter, limiterVersion },
    std::pair { Effect::cleanBoost, cleanBoostVersion },
    std::pair { Effect::analogChorus, analogChorusVersion },
    std::pair { Effect::dimensionChorus, dimensionChorusVersion },
    std::pair { Effect::throughZeroFlanger, throughZeroFlangerVersion },
    std::pair { Effect::multiStagePhaser, multiStagePhaserVersion },
    std::pair { Effect::digitalDelay, digitalDelayVersion },
    std::pair { Effect::toneStackEq, toneStackEqVersion },
    std::pair { Effect::octaver, octaverVersion },
    std::pair { Effect::pitchShifter, pitchShifterVersion },
    std::pair { Effect::detune, detuneVersion },
    std::pair { Effect::harmonizer, harmonizerVersion },
    std::pair { Effect::expressionPitch, expressionPitchVersion },
    std::pair { Effect::polyphonicPitch, polyphonicPitchVersion },
    std::pair { Effect::freeze, freezeVersion },
    std::pair { Effect::swell, swellVersion },
    std::pair { Effect::feedbackSimulator, feedbackSimulatorVersion },
    std::pair { Effect::guitarSynth, guitarSynthVersion },
    std::pair { Effect::stereoWidth, stereoWidthVersion },
    std::pair { Effect::phaseInverter, phaseInverterVersion },
    std::pair { Effect::stereoBalance, stereoBalanceVersion },
    std::pair { Effect::standardGate, noiseControlVersion },
    std::pair { Effect::hardGate, noiseControlVersion },
    std::pair { Effect::softGate, noiseControlVersion },
    std::pair { Effect::adaptiveGate, noiseControlVersion },
    std::pair { Effect::studioGate, noiseControlVersion },
    std::pair { Effect::keyedGate, noiseControlVersion },
    std::pair { Effect::spectralSuppressor, noiseControlVersion },
    std::pair { Effect::redvaleDriveOne, redvaleDriveVersion },
    std::pair { Effect::redvaleDriveTwo, redvaleDriveVersion },
    std::pair { Effect::redvaleChorus, redvaleChorusVersion }
};

bool requiresExpandedCabinetMicrophones(CabinetModel model, CabinetMicrophone mic) noexcept
{
    return !originalCabinetMicrophone(mic) || (model != CabinetModel::crossbeam && mic != CabinetMicrophone::factory);
}
constexpr std::array cabinetControlIntroductions {
    std::pair { Param::cabMicBlend, cabinetBlendVersion },
    std::pair { Param::cabMicInvert, cabinetPolarityVersion },
    std::pair { Param::cabMicDelay, cabinetDelayVersion },
    std::pair { Param::cabLevel, cabinetLevelVersion },
    std::pair { Param::cabPan, cabinetPanVersion },
    std::pair { Param::cabRoom, cabinetRoomVersion }
};
// Existing DAW envelopes store normalized coordinates. Redvale uses an unused
// coordinate to retain every previously published amplifier selection.
constexpr std::array hostAmpOrder { AmpModel::vesper, AmpModel::juniper, AmpModel::loxley, AmpModel::fieldnote,
                                    AmpModel::orison, AmpModel::northwick, AmpModel::marlow, AmpModel::sterling,
                                    AmpModel::alder, AmpModel::crownline, AmpModel::trestle, AmpModel::ironwake, AmpModel::strata,
                                    AmpModel::rookwell, AmpModel::redvale, AmpModel::harbor };
constexpr std::array hostAmpPositions { 0.0f, 0.0625f, 0.125f, 0.25f, 0.3125f, 0.375f,
                                        0.4375f, 0.5f, 0.5625f, 0.625f, 0.6875f, 0.75f, 0.8125f, 0.875f, 0.9375f, 1.0f };
static_assert(hostAmpOrder.size() == ampModelNames.size() && hostAmpPositions.size() == hostAmpOrder.size());

constexpr std::array ampControlIntroductions { Param::ampDepth, Param::ampBias, Param::ampResonance,
                                               Param::ampCut, Param::ampChannelMix, Param::ampDamping, Param::ampFocus,
                                               Param::ampBloom, Param::ampSustain, Param::ampLowDrive, Param::ampWarmth,
                                               Param::ampNotchFrequency, Param::ampDriveBlend };
constexpr int firstAmpControlVersion = 41;
static_assert(std::is_sorted(ampControlIntroductions.begin(), ampControlIntroductions.end()));

juce::NormalisableRange<float> ampModelRange()
{
    constexpr auto last = static_cast<float>(hostAmpPositions.size() - 1);
    return { 0.0f, last,
        [](float, float end, float normalized)
        {
            const auto upper = std::upper_bound(hostAmpPositions.begin(), hostAmpPositions.end(), normalized);
            if (upper == hostAmpPositions.end())
                return end;
            const auto i = static_cast<std::size_t>(upper - hostAmpPositions.begin() - 1);
            return static_cast<float>(i) + (normalized - hostAmpPositions[i])
                                           / (hostAmpPositions[i + 1] - hostAmpPositions[i]);
        },
        [](float, float, float fraction)
        {
            const auto i = std::min(static_cast<std::size_t>(fraction), hostAmpPositions.size() - 2);
            return std::lerp(hostAmpPositions[i], hostAmpPositions[i + 1], fraction - static_cast<float>(i));
        },
        [](float start, float end, float value) { return std::round(std::clamp(value, start, end)); }
    };
}

constexpr AmpModel ampModelFromHost(float choice) noexcept
{
    return hostAmpOrder[index(ampModelFor(choice))];
}

float hostValueForAmpModel(AmpModel model) noexcept
{
    return static_cast<float>(std::find(hostAmpOrder.begin(), hostAmpOrder.end(), model) - hostAmpOrder.begin());
}
constexpr int multiwordRackVersion = 30;

constexpr const char* a2SizeAttribute(Slot slot) noexcept
{
    return std::array { "modelSize", "modelSize2", "modelSize3", "modelSize4" }[assetBank(slot)];
}

constexpr const char* cabinetModelAttribute(Slot slot) noexcept
{
    return std::array { "cabinetModel", "cabinetModel2", "cabinetModel3", "cabinetModel4" }[assetBank(slot)];
}

constexpr const char* cabinetMicrophoneAttribute(Slot slot) noexcept
{
    return std::array { "cabinetMic", "cabinetMic2", "cabinetMic3", "cabinetMic4" }[assetBank(slot)];
}

constexpr const char* cabinetBlendMicrophoneAttribute(Slot slot) noexcept
{
    return std::array { "cabinetBlendMic", "cabinetBlendMic2", "cabinetBlendMic3", "cabinetBlendMic4" }[assetBank(slot)];
}

/// Return the rig attribute for one cabinet's fine microphone offsets.
constexpr const char* cabinetMicAdjustmentAttribute(Slot slot, CabinetMic target) noexcept
{
    if (target == CabinetMic::second)
        return std::array { "cabinetBlendMicPosition", "cabinetBlendMicPosition2", "cabinetBlendMicPosition3", "cabinetBlendMicPosition4" }[assetBank(slot)];
    return std::array { "cabinetMicPosition", "cabinetMicPosition2", "cabinetMicPosition3", "cabinetMicPosition4" }[assetBank(slot)];
}

constexpr const char* cabinetOverrideAttribute(Slot slot) noexcept
{
    return std::array { "cabinetKeepWithNam", "cabinetKeepWithNam2", "cabinetKeepWithNam3", "cabinetKeepWithNam4" }[assetBank(slot)];
}

std::size_t assetGroup(Slot slot) noexcept
{
    switch (assetEffect(slot))
    {
        case Effect::cabinet: return 0;
        case Effect::amp: return 1;
        default: return 2;
    }
}

bool supportsAsset(Effect effect) noexcept
{
    return effect == Effect::amp || effect == Effect::cabinet || effect == Effect::convolutionReverb;
}

juce::String preparingAssetTitle(Slot slot)
{
    switch (assetEffect(slot))
    {
        case Effect::cabinet: return juce::String::fromUTF8("Preparing cabinet IR…");
        case Effect::convolutionReverb: return juce::String::fromUTF8("Preparing reverb IR…");
        default: return juce::String::fromUTF8("Preparing neural capture…");
    }
}

juce::String parameterKey(Param parameter, bool duplicate)
{
    const auto* id = parameters[index(parameter)].id;
    return duplicate ? juce::String(id) + "_2" : juce::String(id);
}

template<typename Visit>
void forEachEffectParameter(Effect effect, Visit visit)
{
    visit(effectSwitches[static_cast<std::size_t>(effect)]);
    for (const auto param : effectPresetParameters(effect))
        visit(param);
    if (effect == Effect::freeze)
        visit(Param::freezeHold);
}

template<typename Visit>
void forEachDuplicateParameter(Visit visit)
{
    for (const auto slot : defaultRackOrder)
    {
        if (!isDuplicate(slot))
            continue;
        const auto effect = effectOf(slot);
        forEachEffectParameter(effect, [&](Param param) { visit(effect, param); });
    }
}

/// Exclusive slot and parameter bounds encoded by a saved rig schema.
struct StateLayout
{
    std::size_t slots, parameterLimit;
};

unsigned parallelFieldBits(int version) noexcept
{
    if (version >= cleanBoostVersion)
        return ParallelSection::fieldBits;
    if (version > 28)
        return 7;
    return version == 4 ? 4u : version <= 12 ? 5u : 6u;
}

/// Keep appended controls outside older layouts so legacy presets restore their original parameter defaults.
StateLayout layoutForVersion(int version) noexcept
{
    constexpr auto previousSlots = acousticSimulatorSlotCount;
    const auto ampRevision = version - firstAmpControlVersion;
    if (ampRevision >= 0 && static_cast<std::size_t>(ampRevision) < ampControlIntroductions.size())
        return { previousSlots, index(ampControlIntroductions[static_cast<std::size_t>(ampRevision)]) };
    switch (version)
    {
        case 1:
        case 2: return { legacyEffectCount, index(Param::chorusOn) };
        case 3:
        case 4: return { pedalCopySlotCount, index(Param::chorusOn) };
        case 5: return { dualRigSlotCount, index(Param::chorusOn) };
        case 6: return { chorusSlotCount, index(Param::flangerOn) };
        case 7: return { flangerSlotCount, index(Param::phaserOn) };
        case 8: return { phaserSlotCount, index(Param::tremoloOn) };
        case 9: return { tremoloSlotCount, index(Param::harmonicTremoloOn) };
        case 10: return { harmonicTremoloSlotCount, index(Param::vibratoOn) };
        case 11: return { vibratoSlotCount, index(Param::rotaryOn) };
        case 12: return { rotarySlotCount, index(Param::vibeOn) };
        case 13: return { vibeSlotCount, index(Param::autoPanOn) };
        case 14: return { autoPanSlotCount, index(Param::bbdOn) };
        case 15: return { bucketBrigadeSlotCount, index(Param::tapeOn) };
        case 16: return { tapeEchoSlotCount, index(Param::pingPongOn) };
        case 17: return { pingPongSlotCount, index(Param::reverseOn) };
        case 18: return { reverseDelaySlotCount, index(Param::multiTapOn) };
        case 19: return { multiTapSlotCount, index(Param::duckingOn) };
        case 20: return { duckingDelaySlotCount, index(Param::modDelayOn) };
        case 21: return { modulatedDelaySlotCount, index(Param::shimmerOn) };
        case 22: return { shimmerDelaySlotCount, index(Param::roomOn) };
        case 23: return { roomReverbSlotCount, index(Param::plateOn) };
        case 24: return { plateReverbSlotCount, index(Param::springOn) };
        case 25: return { springReverbSlotCount, index(Param::chamberOn) };
        case 26: return { chamberReverbSlotCount, index(Param::cathedralOn) };
        case 27: return { cathedralReverbSlotCount, index(Param::ambientOn) };
        case 28: return { ambientReverbSlotCount, index(Param::shimmerReverbOn) };
        case 29: return { shimmerReverbSlotCount, index(Param::reverseReverbOn) };
        case 30: return { reverseReverbSlotCount, index(Param::convolutionReverbOn) };
        case 31: return { convolutionReverbSlotCount, index(Param::graphicEqOn) };
        case 32: return { graphicEqSlotCount, index(Param::tenBandEqOn) };
        case 33: return { tenBandEqSlotCount, index(Param::highPassOn) };
        case 34: return { highPassSlotCount, index(Param::lowPassOn) };
        case 35: return { lowPassSlotCount, index(Param::wahOn) };
        case 36: return { wahSlotCount, index(Param::autoWahOn) };
        case 37: return { autoWahSlotCount, index(Param::envelopeFilterOn) };
        case 38: return { envelopeFilterSlotCount, index(Param::resonantFilterOn) };
        case 39: return { resonantFilterSlotCount, index(Param::acousticSimulatorOn) };
        case 40: return { previousSlots, index(Param::ampModel) };
        case 54:
        case cabinetModelVersion:
        case cabinetMicrophoneVersion: return { previousSlots, index(Param::cabMicBlend) };
        case cabinetBlendVersion: return { previousSlots, index(Param::cabMicInvert) };
        case cabinetPolarityVersion: return { previousSlots, index(Param::cabMicDelay) };
        case cabinetDelayVersion: return { previousSlots, index(Param::cabLevel) };
        case cabinetLevelVersion: return { previousSlots, index(Param::cabPan) };
        case cabinetPanVersion:
        case cabinetConvolutionVersion:
        case expandedCabinetMicrophoneVersion:
        case cabinetOverrideVersion: return { previousSlots, index(Param::namCalibrateInput) };
        case captureCalibrationVersion: return { previousSlots, index(Param::transparentOn) };
        case transparentOverdriveVersion: return { transparentOverdriveSlotCount, index(Param::bluesOn) };
        case bluesOverdriveVersion: return { bluesOverdriveSlotCount, index(Param::midBoostOn) };
        case midBoostOverdriveVersion: return { midBoostOverdriveSlotCount, index(Param::britishOn) };
        case britishDistortionVersion: return { britishDistortionSlotCount, index(Param::hardClipOn) };
        case hardClipDistortionVersion: return { hardClipDistortionSlotCount, index(Param::modernOn) };
        case modernDistortionVersion: return { modernDistortionSlotCount, index(Param::metalOn) };
        case metalDistortionVersion: return { metalDistortionSlotCount, index(Param::siliconFuzzOn) };
        case siliconFuzzVersion: return { siliconFuzzSlotCount, index(Param::germaniumFuzzOn) };
        case germaniumFuzzVersion: return { germaniumFuzzSlotCount, index(Param::octaveFuzzOn) };
        case octaveFuzzVersion: return { octaveFuzzSlotCount, index(Param::tubeSaturationOn) };
        case tubeSaturationVersion: return { tubeSaturationSlotCount, index(Param::tapeSaturationOn) };
        case tapeSaturationVersion: return { tapeSaturationSlotCount, index(Param::cleanCrunchOn) };
        case cleanCrunchVersion: return { cleanCrunchSlotCount, index(Param::optoOn) };
        case opticalCompressorVersion: return { opticalCompressorSlotCount, index(Param::fetOn) };
        case fetCompressorVersion: return { fetCompressorSlotCount, index(Param::sustainOn) };
        case guitarSustainerVersion: return { guitarSustainerSlotCount, index(Param::suppressOn) };
        case noiseSuppressorVersion: return { noiseSuppressorSlotCount, index(Param::volumePedalOn) };
        case volumePedalVersion: return { volumePedalSlotCount, index(Param::expanderOn) };
        case expanderVersion: return { expanderSlotCount, index(Param::limiterOn) };
        case limiterVersion: return { limiterSlotCount, index(Param::cleanBoostOn) };
        case cleanBoostVersion: return { cleanBoostSlotCount, index(Param::analogChorusOn) };
        case analogChorusVersion: return { analogChorusSlotCount, index(Param::dimensionChorusOn) };
        case dimensionChorusVersion: return { dimensionChorusSlotCount, index(Param::throughZeroFlangerOn) };
        case throughZeroFlangerVersion: return { throughZeroFlangerSlotCount, index(Param::multiStagePhaserOn) };
        case multiStagePhaserVersion: return { multiStagePhaserSlotCount, index(Param::digitalDelayOn) };
        case digitalDelayVersion: return { digitalDelaySlotCount, index(Param::toneStackEqOn) };
        case toneStackEqVersion: return { toneStackEqSlotCount, index(Param::octaverOn) };
        case octaverVersion: return { octaverSlotCount, index(Param::pitchShiftOn) };
        case pitchShifterVersion: return { pitchShifterSlotCount, index(Param::detuneOn) };
        case detuneVersion: return { detuneSlotCount, index(Param::harmonyOn) };
        case harmonizerVersion: return { harmonizerSlotCount, index(Param::expressionPitchOn) };
        case expressionPitchVersion: return { expressionPitchSlotCount, index(Param::polyPitchOn) };
        case polyphonicPitchVersion: return { polyphonicPitchSlotCount, index(Param::freezeOn) };
        case freezeVersion: return { freezeSlotCount, index(Param::swellOn) };
        case swellVersion: return { swellSlotCount, index(Param::feedbackOn) };
        case feedbackSimulatorVersion: return { feedbackSimulatorSlotCount, index(Param::guitarSynthOn) };
        case guitarSynthVersion: return { guitarSynthSlotCount, index(Param::stereoWidthOn) };
        case stereoWidthVersion: return { stereoWidthSlotCount, index(Param::phaseInverterOn) };
        case phaseInverterVersion: return { phaseInverterSlotCount, index(Param::branchALevel) };
        case branchMixerVersion: return { phaseInverterSlotCount, index(Param::abyMode) };
        case abyVersion: return { phaseInverterSlotCount, index(Param::stereoBalanceOn) };
        case stereoBalanceVersion: return { stereoBalanceSlotCount, index(Param::standardGateOn) };
        case noiseControlVersion:
        case a2SizeVersion: return { preRedvaleDriveSlotCount, index(Param::driveOversampling) };
        case driveOversamplingVersion: return { preRedvaleDriveSlotCount, index(Param::ampOversampling) };
        case ampOversamplingVersion: return { preRedvaleDriveSlotCount, index(Param::britishOversampling) };
        case selectableDriveOversamplingVersion: return { preRedvaleDriveSlotCount, index(Param::cabRoom) };
        case cabinetRoomVersion:
        case cabinetMicPositionVersion: return { preRedvaleDriveSlotCount, index(Param::redvaleNormalGain) };
        case redvaleChannelVersion: return { preRedvaleDriveSlotCount, index(Param::pingPongPairs) };
        case pingPongPairsVersion: return { preRedvaleDriveSlotCount, index(Param::redvaleDriveOneOn) };
        case redvaleDriveVersion: return { preRedvaleChorusSlotCount, index(Param::redvaleChorusOn) };
        case redvaleChorusVersion: return { slotCount, index(Param::pingPongDottedQuarter) };
        case pingPongDottedQuarterVersion: return { slotCount, index(Param::redvaleChorusWide) };
        case redvaleChorusWideVersion: return { slotCount, index(Param::routeMacroA) };
        default: return { slotCount, parameterCount };
    }
}

// Each historical schema has its own slot count and split width. Decode with
// that layout before expanding to today's rack to preserve old edits.
std::optional<RackChain> readRouting(const juce::XmlElement& document, int version)
{
    auto members = legacyEffectMask;
    const auto encodedSlots = layoutForVersion(version).slots;
    if (version >= 2)
    {
        const auto encodedMask = document.getStringAttribute("modules").toStdString();
        constexpr auto wordBits = SlotMask::bitsPerWord;
        const auto wordLimit = version < multiwordRackVersion ? 1u : (encodedSlots + wordBits - 1) / wordBits;
        if (static_cast<std::size_t>(std::ranges::count(encodedMask, ':')) >= wordLimit)
            return std::nullopt;
        const auto parsed = SignalRouting::decodeMembership(encodedMask, slotMaskFor(encodedSlots));
        if (!parsed)
            return std::nullopt;
        members = *parsed;
    }
    if (version < 3)
    {
        constexpr int defaultLegacyOrder = 0xfac688;
        const auto order = SignalRouting::decodeLegacyOrder(static_cast<unsigned>(document.getIntAttribute("order", defaultLegacyOrder)));
        return isValid(order) ? std::optional<RackChain>(RackChain{ order, members }) : std::nullopt;
    }
    const auto encoded = document.getStringAttribute("rackOrder");
    RackOrder order;
    if (version >= 6)
    {
        const auto text = encoded.toStdString();
        const auto decoded = version < multiwordRackVersion ? SignalRouting::decodeLegacyRack(text, encodedSlots)
                                                            : SignalRouting::decodeRack(text, encodedSlots);
        if (!decoded)
            return std::nullopt;
        order = *decoded;
    }
    else
    {
        if (encoded.isEmpty() || encoded.length() > static_cast<int>(encodedSlots)
            || !encoded.containsOnly("0123456789abcdefABCDEF"))
            return std::nullopt;
        order = SignalRouting::decodeLegacyRack(static_cast<std::uint64_t>(encoded.getHexValue64()), encodedSlots);
    }
    auto parallel = ParallelSection {};
    if (version >= 4)
    {
        const auto shape = document.getStringAttribute("parallel");
        const auto width = parallelFieldBits(version);
        const auto digits = version >= cleanBoostVersion ? 8 : version <= 28 ? 6 : 7;
        if (shape.isEmpty() || shape.length() > digits || !shape.containsOnly("0123456789")
            || shape.getIntValue() >= (1 << (3u * width)))
            return std::nullopt;
        parallel = ParallelSection::decode(static_cast<std::size_t>(shape.getIntValue()), width);
    }
    RackChain chain { order, members, parallel };
    if (version >= pathGraphVersion)
    {
        const auto graph = PathGraph::decode(document.getStringAttribute("pathGraph").toStdString());
        if (!graph)
            return {};
        chain.graph = *graph;
    }
    else if (document.hasAttribute("pathGraph"))
        return {};
    return chain.valid() ? std::optional { chain } : std::nullopt;
}
} // namespace

Processor::Processor(std::optional<RecentPresets> recentPresets)
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::mono(), true)
                                      .withInput("Gate Key", juce::AudioChannelSet::stereo(), false)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      state(*this, nullptr, "CyfrinAutomation", createParameters()),
      presetHistory(std::move(recentPresets))
{
    if (wrapperType == wrapperType_Standalone)
    {
        // The standalone player negotiates one input and one output bus. A disabled aux bus still counts as a bus.
        removeBus(true);
        recorder = std::make_unique<Recorder>();
        takePlayback = std::make_unique<AudioFilePlayer>();
        diPlayback = std::make_unique<AudioFilePlayer>();
        projectPlayback = std::make_unique<ProjectPlayback>();
        practice = std::make_unique<PracticeSession>();
        looper = std::make_unique<PerformanceLooper>();
        midiSwitches = std::make_unique<MidiSwitches>();
        midiPresets = std::make_unique<MidiPresetPrograms>();
        livePreload = std::make_unique<LivePresetPreload>();
    }
    for (std::size_t i = 0; i < parameters.size(); ++i)
        rawParameters[i] = state.getRawParameterValue(parameters[i].id);
    forEachDuplicateParameter([this](Effect effect, Param param)
    {
        duplicateParameters[index(param)] = state.getRawParameterValue(parameterId(duplicateSlot(effect), param));
    });
    for (const auto& asset : rigAssetKeys)
        assetFor(asset.slot).message = factoryAssetTitle(asset.slot);
    setLatencySamples(static_cast<int>(Engine::latency));
    startTimerHz(midiSwitches ? 120 : 30);
}

Processor::~Processor()
{
    stopTimer();
    livePreload.reset();
    assetWorker.removeAllJobs(true, -1);
    cancelPendingUpdate();
}

void Processor::timerCallback()
{
    const auto key = index(Param::studioGateLookahead);
    const std::array lookahead { rawParameters[key]->load(std::memory_order_relaxed) >= 0.5f,
                                duplicateParameters[key]->load(std::memory_order_relaxed) >= 0.5f };
    if (lookahead != lastStudioLookahead)
    {
        lastStudioLookahead = lookahead;
        reportLatency();
    }
    if (midiSwitches == nullptr)
        return;
    const auto program = pendingMidiProgram.exchange(-1, std::memory_order_relaxed);
    if (program >= 0)
        recallMidiPreset(program);

    // Use the same parameter path as the on-screen switches. JUCE host and UI notifications stay off the audio thread.
    const auto toggles = midiSwitches->takeToggles();
    if (toggles[static_cast<unsigned>(MidiSwitches::Target::rigBypass)])
        setRigBypassed(getBypassParameter()->getValue() < 0.5f);

    for (const auto slot : defaultRackOrder)
        if (toggles[static_cast<unsigned>(MidiSwitches::rackTarget(slot))])
            triggerEffectFootswitch(slot);

    if (const auto mode = midiSwitches->takeAbySelection())
    {
        const auto chain = routing.state().chain;
        if (chain.parallel.active() || chain.graph.hasBlend())
            setParameterValue(Param::abyMode, static_cast<float>(*mode));
    }

    const auto positions = midiSwitches->takeExpressionPositions();
    if (std::ranges::any_of(positions, [](int value) { return value >= 0; }))
    {
        const auto chain = routing.state().chain;
        for (std::size_t i = 0; i < positions.size(); ++i)
        {
            const auto& control = MidiSwitches::expressionControls[i];
            if (positions[i] >= 0 && (control.slot == Slot::count || chain.contains(control.slot)))
                setParameterValue(control.parameter, static_cast<float>(positions[i]) * (100.0f / 127.0f),
                                  isDuplicate(control.slot));
        }
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout Processor::createParameters()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const auto add = [&layout](Param param, const juce::ParameterID& id, const juce::String& name)
    {
        const auto& info = parameters[index(param)];
        if (info.toggle)
            layout.add(std::make_unique<juce::AudioParameterBool>(id, name, info.initial > 0.5f,
                juce::AudioParameterBoolAttributes().withAutomatable(param != Param::studioGateLookahead)));
        else if (param == Param::abyMode)
        {
            juce::StringArray choices;
            for (const auto* mode : abyModeNames)
                choices.add(mode);
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, name, choices, static_cast<int>(info.initial)));
        }
        else if (isDelayDivision(param))
        {
            juce::StringArray choices;
            for (const auto& division : delayDivisions)
                choices.add(division.name);
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, name, choices, static_cast<int>(info.initial)));
        }
        else if (param == Param::suppressHum)
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, name,
                juce::StringArray { "Off", "50 Hz", "60 Hz" }, static_cast<int>(info.initial)));
        else if (param == Param::vibeMode)
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, name,
                juce::StringArray { "Chorus", "Vibrato" }, static_cast<int>(info.initial)));
        else if (param == Param::multiStagePhaserStages)
        {
            juce::StringArray choices;
            for (const auto count : MultiStagePhaser::stageCounts)
                choices.add(juce::String(static_cast<int>(count)));
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, name, choices, static_cast<int>(info.initial)));
        }
        else if (param == Param::harmonyKey || param == Param::harmonyScale || param == Param::harmonyInterval)
        {
            juce::StringArray choices;
            if (param == Param::harmonyInterval)
                for (const auto& interval : harmonyIntervals)
                    choices.add(interval.name);
            else
            {
                const std::span<const char* const> names = param == Param::harmonyKey
                    ? std::span<const char* const>(harmonyKeys) : std::span<const char* const>(harmonyScales);
                for (const auto* label : names)
                    choices.add(label);
            }
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, name, choices, static_cast<int>(info.initial)));
        }
        else if (param == Param::pingPongStart)
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, name,
                juce::StringArray { "Left", "Right" }, static_cast<int>(info.initial)));
        else if (param == Param::feedbackHarmonic || param == Param::guitarSynthWave)
        {
            juce::StringArray choices;
            const auto& labels = param == Param::feedbackHarmonic ? feedbackHarmonics : guitarSynthWaveforms;
            for (const auto* label : labels)
                choices.add(label);
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, name, choices, static_cast<int>(info.initial)));
        }
        else if (param == Param::envelopeFilterMode || param == Param::resonantFilterMode)
        {
            juce::StringArray names;
            const auto choiceCount = param == Param::envelopeFilterMode ? index(ResonantMode::notch) : resonantModeNames.size();
            for (const auto* mode : std::span(resonantModeNames).first(choiceCount))
                names.add(mode);
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, name, names, static_cast<int>(info.initial)));
        }
        else if (param == Param::ampModel)
        {
            const auto names = juce::AudioParameterFloatAttributes{}
                .withStringFromValueFunction([](float choice, int length)
                {
                    const juce::String title(ampModelNames[index(ampModelFromHost(choice))]);
                    return length > 0 ? title.substring(0, length) : title;
                })
                .withValueFromStringFunction([](const juce::String& text)
                {
                    for (const auto model : hostAmpOrder)
                        if (text.trim().equalsIgnoreCase(ampModelNames[index(model)]))
                            return hostValueForAmpModel(model);
                    return 0.0f;
                });
            layout.add(std::make_unique<juce::AudioParameterFloat>(id, name, ampModelRange(), info.initial, names));
        }
        else if (param == Param::ampBright || param == Param::ampTight || param == Param::ampChime
                 || param == Param::ampBoost || param == Param::ampLead || param == Param::ampCascade
                 || param == Param::ampFat || param == Param::ampSilk || param == Param::ampContour || param == Param::ampPad
                 || param == Param::ampNotch || param == Param::ampDeep)
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, name,
                juce::StringArray { "Off", "On" }, static_cast<int>(info.initial)));
        else if (param == Param::acousticSimulatorVoice)
        {
            juce::StringArray names;
            for (const auto* voice : acousticVoiceNames)
                names.add(voice);
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, name, names, static_cast<int>(info.initial)));
        }
        else if (param == Param::highPassSlope || param == Param::lowPassSlope)
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, name,
                juce::StringArray { juce::String(ButterworthResponse::slopeDbPerOctave(false)) + " dB/oct",
                                    juce::String(ButterworthResponse::slopeDbPerOctave(true)) + " dB/oct" },
                static_cast<int>(info.initial)));
        else if (const auto choices = noiseParameterChoices(param); !choices.empty())
        {
            juce::StringArray names;
            for (const auto* choice : choices)
                names.add(choice);
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, name, names, static_cast<int>(info.initial)));
        }
        else if (const auto choices = oversamplingChoicesFor(param); !choices.empty())
        {
            juce::StringArray names;
            for (const auto* choice : choices)
                names.add(juce::String::fromUTF8(choice));
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, name, names, static_cast<int>(info.initial)));
        }
        else if (param == Param::cabPan || param == Param::branchAPan || param == Param::branchBPan
                 || param == Param::stereoBalancePosition)
        {
            const auto directions = juce::AudioParameterFloatAttributes{}
                .withStringFromValueFunction([](float value, int limit)
                {
                    const auto position = juce::roundToInt(value);
                    const juce::String text = position == 0 ? "Center"
                        : juce::String(position < 0 ? "L " : "R ") + juce::String(std::abs(position));
                    return limit > 0 ? text.substring(0, limit) : text;
                })
                .withValueFromStringFunction([](const juce::String& value)
                {
                    const auto text = value.trim();
                    if (text.startsWithIgnoreCase("L"))
                        return -std::abs(text.substring(1).getFloatValue());
                    if (text.startsWithIgnoreCase("R"))
                        return std::abs(text.substring(1).getFloatValue());
                    return text.getFloatValue();
                });
            const juce::NormalisableRange<float> range { info.minimum, info.maximum, info.step };
            layout.add(std::make_unique<juce::AudioParameterFloat>(id, name, range, info.initial, directions));
        }
        else
        {
            juce::NormalisableRange<float> range { info.minimum, info.maximum, info.step };
            const auto unit = std::string_view(info.unit);
            const auto newTime = param >= Param::standardGateOn && unit == "ms";
            if (unit == "Hz" || newTime)
                range.setSkewForCentre(std::sqrt(std::max(info.minimum, info.step) * info.maximum));
            layout.add(std::make_unique<juce::AudioParameterFloat>(id, name, range, info.initial,
                juce::AudioParameterFloatAttributes().withLabel(info.unit)));
        }
    };
    for (std::size_t i = 0; i < index(Param::branchBlend); ++i)
        add(static_cast<Param>(i), juce::ParameterID(parameters[i].id, 1), parameters[i].name);
    const auto addCopy = [&add](Effect effect, Param param, int version)
    {
        const auto isEnableSwitch = param == effectSwitches[static_cast<std::size_t>(effect)];
        const auto* control = version >= 5 && isEnableSwitch ? "Enabled" : parameters[index(param)].name;
        const auto name = juce::String(effectNames[static_cast<std::size_t>(effect)]) + " 2 " + control;
        add(param, juce::ParameterID(parameterId(duplicateSlot(effect), param), version), name);
    };
    forEachDuplicateParameter([&addCopy](Effect effect, Param param)
    {
        if (effect < Effect::chorus && !supportsAsset(effect) && param != Param::driveOversampling)
            addCopy(effect, param, 2);
    });
    const auto& blend = parameters[index(Param::branchBlend)];
    add(Param::branchBlend, juce::ParameterID(blend.id, 3), blend.name);
    forEachDuplicateParameter([&addCopy](Effect effect, Param param)
    {
        if ((effect == Effect::amp || effect == Effect::cabinet) && index(param) < index(Param::ampModel))
            addCopy(effect, param, 4);
    });
    const auto addEffect = [&](Effect effect, int version)
    {
        const auto position = static_cast<std::size_t>(effect);
        const auto prefix = juce::String(effectNames[position]) + " ";
        // Preserve host parameter ordering. Quality controls are appended with their own version.
        const auto belongsToOriginalGroup = [](Param param)
        {
            return param != Param::expanderKnee && param != Param::pingPongPairs
                && param != Param::pingPongDottedQuarter && param != Param::redvaleChorusWide && !isOversamplingParameter(param);
        };
        forEachEffectParameter(effect, [&](Param param)
        {
            if (!belongsToOriginalGroup(param))
                return;
            const auto& info = parameters[index(param)];
            add(param, juce::ParameterID(info.id, version), prefix + (param == effectSwitches[position] ? "Enabled" : info.name));
        });
        forEachEffectParameter(effect, [&](Param param)
        {
            if (belongsToOriginalGroup(param))
                addCopy(effect, param, version);
        });
    };
    addEffect(Effect::chorus, 5);
    addEffect(Effect::flanger, 6);
    addEffect(Effect::phaser, 7);
    addEffect(Effect::tremolo, 8);
    addEffect(Effect::harmonicTremolo, 9);
    addEffect(Effect::vibrato, 10);
    addEffect(Effect::rotary, 11);
    addEffect(Effect::vibe, 12);
    addEffect(Effect::autoPan, 13);
    addEffect(Effect::bucketBrigade, 14);
    addEffect(Effect::tapeEcho, 15);
    addEffect(Effect::pingPong, 16);
    addEffect(Effect::reverseDelay, 17);
    addEffect(Effect::multiTap, 18);
    addEffect(Effect::duckingDelay, 19);
    addEffect(Effect::modulatedDelay, 20);
    addEffect(Effect::shimmerDelay, 21);
    addEffect(Effect::roomReverb, 22);
    addEffect(Effect::plateReverb, 23);
    addEffect(Effect::springReverb, 24);
    addEffect(Effect::chamberReverb, 25);
    addEffect(Effect::cathedralReverb, 26);
    addEffect(Effect::ambientReverb, 27);
    addEffect(Effect::shimmerReverb, 28);
    addEffect(Effect::reverseReverb, 29);
    addEffect(Effect::convolutionReverb, 30);
    addEffect(Effect::graphicEq, 31);
    addEffect(Effect::tenBandEq, 32);
    addEffect(Effect::highPass, 33);
    addEffect(Effect::lowPass, 34);
    addEffect(Effect::wah, 35);
    addEffect(Effect::autoWah, 36);
    addEffect(Effect::envelopeFilter, 37);
    addEffect(Effect::resonantFilter, 38);
    addEffect(Effect::acousticSimulator, 39);
    add(Param::ampModel, juce::ParameterID("amp_model", 40), "Amp Model");
    addCopy(Effect::amp, Param::ampModel, 40);
    for (const auto& [control, model] : ampModelControls)
    {
        if (control >= Param::redvaleNormalGain)
            continue;
        const auto& info = parameters[index(control)];
        const auto nextRelease = std::upper_bound(ampControlIntroductions.begin(), ampControlIntroductions.end(), control);
        const auto introduced = firstAmpControlVersion - 1 + static_cast<int>(nextRelease - ampControlIntroductions.begin());
        add(control, juce::ParameterID(info.id, introduced), "Amplifier " + juce::String(info.name));
        addCopy(Effect::amp, control, introduced);
    }
    const auto addCabinetControl = [&](Param control, int introduced)
    {
        const auto& info = parameters[index(control)];
        add(control, juce::ParameterID(info.id, introduced), "Cabinet " + juce::String(info.name));
        addCopy(Effect::cabinet, control, introduced);
    };
    for (const auto& [control, introduced] : cabinetControlIntroductions)
        if (introduced < cabinetRoomVersion)
            addCabinetControl(control, introduced);
    for (const auto control : namCalibrationParams)
    {
        const auto& info = parameters[index(control)];
        add(control, juce::ParameterID(info.id, captureCalibrationVersion), "Amplifier " + juce::String(info.name));
        addCopy(Effect::amp, control, captureCalibrationVersion);
    }
    for (const auto& [effect, version] : recentRackAdditions)
        if (version < branchMixerVersion)
            addEffect(effect, version);
    for (const auto& strip : branchMixerControls)
        for (const auto control : strip)
        {
            const auto& info = parameters[index(control)];
            add(control, juce::ParameterID(info.id, branchMixerVersion), info.name);
        }
    const auto& routingMode = parameters[index(Param::abyMode)];
    add(Param::abyMode, juce::ParameterID(routingMode.id, abyVersion), routingMode.name);
    // Append modules introduced after the routing controls in host parameter order.
    for (const auto& [effect, version] : recentRackAdditions)
        if (version > abyVersion && version < redvaleDriveVersion)
            addEffect(effect, version);
    const auto& knee = parameters[index(Param::expanderKnee)];
    add(Param::expanderKnee, juce::ParameterID(knee.id, noiseControlVersion), "Expander Knee");
    addCopy(Effect::expander, Param::expanderKnee, noiseControlVersion);
    const auto& oversampling = parameters[index(Param::driveOversampling)];
    add(Param::driveOversampling, juce::ParameterID(oversampling.id, driveOversamplingVersion), "Ember Oversampling");
    addCopy(Effect::drive, Param::driveOversampling, driveOversamplingVersion);
    add(Param::ampOversampling, juce::ParameterID(parameters[index(Param::ampOversampling)].id, ampOversamplingVersion),
        "Amp Oversampling");
    addCopy(Effect::amp, Param::ampOversampling, ampOversamplingVersion);
    for (const auto& [effect, control] : selectableDriveOversampling)
    {
        const auto& info = parameters[index(control)];
        const auto name = juce::String(effectNames[static_cast<std::size_t>(effect)]) + " " + info.name;
        add(control, juce::ParameterID(info.id, selectableDriveOversamplingVersion), name);
        addCopy(effect, control, selectableDriveOversamplingVersion);
    }
    // Append the new cabinet control so existing host parameter positions stay stable.
    addCabinetControl(Param::cabRoom, cabinetRoomVersion);
    for (const auto& [control, model] : ampModelControls)
    {
        if (control < Param::redvaleNormalGain)
            continue;
        const auto& info = parameters[index(control)];
        add(control, juce::ParameterID(info.id, redvaleChannelVersion), "Redvale " + juce::String(info.name));
        addCopy(Effect::amp, control, redvaleChannelVersion);
    }
    const auto& repeatPairs = parameters[index(Param::pingPongPairs)];
    add(Param::pingPongPairs, juce::ParameterID(repeatPairs.id, pingPongPairsVersion), "Ping-Pong Delay Paired repeats");
    addCopy(Effect::pingPong, Param::pingPongPairs, pingPongPairsVersion);
    addEffect(Effect::redvaleDriveOne, redvaleDriveVersion);
    addEffect(Effect::redvaleDriveTwo, redvaleDriveVersion);
    addEffect(Effect::redvaleChorus, redvaleChorusVersion);
    const auto& dottedQuarter = parameters[index(Param::pingPongDottedQuarter)];
    add(Param::pingPongDottedQuarter, juce::ParameterID(dottedQuarter.id, pingPongDottedQuarterVersion),
        "Ping-Pong Delay Dotted quarter");
    addCopy(Effect::pingPong, Param::pingPongDottedQuarter, pingPongDottedQuarterVersion);
    const auto& wide = parameters[index(Param::redvaleChorusWide)];
    add(Param::redvaleChorusWide, juce::ParameterID(wide.id, redvaleChorusWideVersion), "Redvale Chorus Wide");
    addCopy(Effect::redvaleChorus, Param::redvaleChorusWide, redvaleChorusWideVersion);
    for (auto i = index(Param::routeMacroA); i < parameterCount; ++i)
        add(Param(i), juce::ParameterID(parameters[i].id, pathGraphVersion), parameters[i].name);
    return layout;
}

juce::String Processor::parameterId(Slot slot, Param parameter)
{
    return parameterKey(parameter, isDuplicate(slot));
}

void Processor::prepareToPlay(double sampleRate, int blockSize)
{
    const juce::ScopedLock lock(getCallbackLock());
    std::unique_lock assetLock(assets);
    rate = sampleRate;
    hardwareLoopbackFrames.store(0, std::memory_order_relaxed);
    const auto mode = cabinetMode.selected;
    midiBypass.store(false, std::memory_order_relaxed);
    Engine::RigAssets prepared;
    for (const auto& key : rigAssetKeys)
    {
        auto& asset = assetFor(key.slot);
        asset.active = false;
        asset.calibration = {};
        asset.canSelectA2Size = false;
        asset.message = factoryAssetTitle(key.slot, asset.cabinet.model);
        if (asset.file == juce::File() && asset.cabinet == CabinetVoicing{})
            continue;
        try
        {
            auto loaded = prepareAsset(key.slot, asset.file, sampleRate, asset.cabinet, mode, asset.a2Size);
            asset.calibration = loaded.calibration();
            asset.canSelectA2Size = loaded.canSelectA2Size();
            loaded.storeIn(prepared, key.slot);
            asset.active = asset.file != juce::File();
            asset.message = std::move(loaded.title);
        }
        catch (const std::exception& error)
        {
            asset.message += juce::String::fromUTF8(" · ") + juce::String(error.what());
        }
    }
    engine.prepareRig(sampleRate, std::move(prepared), mode, midiSwitches != nullptr);
    lastPresetRender.reset();
    signals.setSampleRate(sampleRate);
    comparisonPlayback.setSampleRate(static_cast<unsigned>(std::lround(sampleRate)));
    cabinetMode.active = mode;
    displayedRate.store(static_cast<float>(sampleRate), std::memory_order_relaxed);
    assetLock.unlock();
    reportLatency();
    if (recorder)
    {
        monitorGain.reset(sampleRate, 0.008);
        monitorGain.setCurrentAndTargetValue(monitorMuted() ? 0.0f : 1.0f);
        microphoneMonitor.setSize(1, std::max(0, blockSize));
        projectPlayback->stop();
        projectPlayback->prepareInputMonitor(sampleRate, blockSize);
        projectPlayback->setCueAvailable(getMainBusNumOutputChannels() == 4);
        recorder->prepare(sampleRate, getTotalNumInputChannels(), std::min(2, getMainBusNumOutputChannels()));
        takePlayback->prepare(blockSize, sampleRate);
        diPlayback->prepare(blockSize, sampleRate);
        practice->prepare(blockSize, sampleRate);
        looper->prepare(sampleRate);
    }
}

void Processor::releaseResources()
{
    hardwareLoopbackFrames.store(0, std::memory_order_relaxed);
    signals.setSampleRate(0.0);
    comparisonPlayback.setSampleRate(0);
    monitorMixActive.store(false, std::memory_order_relaxed);
    if (recorder)
    {
        recorder->deviceStopped();
        projectPlayback->setCueAvailable(false);
        projectPlayback->stop();
        takePlayback->release();
        diPlayback->release();
        practice->release();
        looper->release();
    }
    const std::scoped_lock lock(assets);
    rate = 0;
}

void Processor::setMeasuredLoopbackFrames(int frames, int sampleRate) noexcept
{
    hardwareLoopbackFrames.store(sampleRate == juce::roundToInt(displaySampleRate()) && frames > 0 && frames <= sampleRate ? frames : 0,
                                 std::memory_order_relaxed);
}

int Processor::measuredLoopbackFrames(int sampleRate) const noexcept
{
    return sampleRate == juce::roundToInt(displaySampleRate()) ? hardwareLoopbackFrames.load(std::memory_order_relaxed) : 0;
}

bool Processor::isBusesLayoutSupported(const BusesLayout& layout) const
{
    const auto input = layout.getMainInputChannelSet();
    const auto output = layout.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono();
    const auto stereo = juce::AudioChannelSet::stereo();
    if (layout.inputBuses.size() > 1)
    {
        const auto key = layout.inputBuses[1];
        if (!key.isDisabled() && (wrapperType == wrapperType_Standalone || (key != mono && key != stereo)))
            return false;
    }
    if (wrapperType == wrapperType_Standalone)
        // Three outputs can occur while selecting the second pair. Its unpaired leg stays silent.
        return input.size() <= maximumRecorderInputs && (output == mono || output == stereo || output.size() == 3 || output.size() == 4);
    return (input == mono && (output == mono || output == stereo)) || (input == stereo && output == stereo);
}

bool Processor::canRemoveBus(bool isInput) const
{
    return isInput && wrapperType == wrapperType_Standalone && getBusCount(true) > 1;
}

void Processor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) { process(buffer, midi, false); }
void Processor::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) { process(buffer, midi, true); }

// Audio callback path. Preset recall and host notifications are deferred to the
// message-thread timer. Recorder taps copy into prepared storage.
void Processor::process(juce::AudioBuffer<float>& channels, juce::MidiBuffer& midi, bool bypassed)
{
    juce::ScopedNoDenormals noDenormals;
    int program = -1;
    for (const auto event : midi)
    {
        const auto* data = event.data;
        if (event.numBytes == 3 && (data[0] & 0xf0) == 0xb0 && data[1] == 102)
            midiBypass.store(data[2] >= 64, std::memory_order_relaxed);
        if (midiPresets && event.numBytes == 2 && (data[0] & 0xf0) == 0xc0)
            if ((data[1] < MidiPresetPrograms::firstUserProgram && data[1] < factoryCatalog.size())
                || midiPresets->isAssigned(data[1]))
                program = data[1];
    }
    if (program >= 0)
        pendingMidiProgram.store(program, std::memory_order_relaxed);
    if (channels.getNumChannels() < 1 || channels.getNumSamples() < 1)
    {
        midi.clear();
        return;
    }

    const auto presetBefore = presetRenderRevision.load(std::memory_order_acquire);
    auto bpm = static_cast<double>(localTempo.load(std::memory_order_relaxed));
    if (wrapperType != wrapperType_Standalone)
        if (auto* playhead = getPlayHead())
            if (const auto position = playhead->getPosition())
                if (const auto hostTempo = position->getBpm(); hostTempo && std::isfinite(*hostTempo))
                    bpm = *hostTempo;
    bpm = std::clamp(bpm, minimumTempo, maximumTempo);

    const auto inputs = getMainBusNumInputChannels();
    // Wide device buffers may alias raw inputs with the headphone outputs. Keep rig and recording taps stereo.
    const auto outputs = std::min(channels.getNumChannels(), getMainBusNumOutputChannels());
    const auto workingChannels = recorder ? std::min(2, outputs) : channels.getNumChannels();
    juce::AudioBuffer<float> buffer(channels.getArrayOfWritePointers(), workingChannels, channels.getNumSamples());
    const auto stereo = getMainBusNumOutputChannels() > 1 && buffer.getNumChannels() > 1;
    const auto* keyBus = getBus(true, 1);
    auto keyView = keyBus != nullptr ? keyBus->getBusBuffer(channels) : juce::AudioBuffer<float> {};
    const auto keyChannels = keyView.getNumChannels();
    const ExternalGateKey key { keyChannels > 0 ? keyView.getReadPointer(0) : nullptr,
                                keyChannels > 1 ? keyView.getReadPointer(1) : nullptr };
    const auto recording = recorder ? recorder->beginBlock(channels) : Recorder::Block {};
    const auto projectMode = projectPlayback ? projectPlayback->mode() : ProjectPlayback::Mode::stopped;
    const auto auditioningProject = projectMode == ProjectPlayback::Mode::audition;
    const auto auditioningDI = diPlayback && diPlayback->isPlaying() && projectMode == ProjectPlayback::Mode::stopped
        && !Recorder::busy(recorder->state());
    if (recorder && projectMode == ProjectPlayback::Mode::stopped && !auditioningDI && !Recorder::busy(recorder->state()))
        recorder->retainIdea(channels);
    const auto capturesMonitor = recording.capturesPracticeMix || recording.capturesBackingTrack;
    const auto projectInput = projectPlayback ? projectPlayback->stageInputMonitor(channels, inputs, capturesMonitor || auditioningDI)
                                             : ProjectPlayback::InputMonitorBlock {};
    const juce::AudioBuffer<float>* secondRig = nullptr;
    if (recording.secondRigInput >= 0)
        secondRig = recorder->renderSecondRig(channels, recording);
    else if (projectPlayback && projectInput.secondRigInput >= 0 && projectInput.secondRigInput < inputs)
        secondRig = projectPlayback->renderIdleSecondary(channels, projectInput.secondRigInput);
    const auto assignedRigInput = recording.projectRigInput >= 0 ? recording.projectRigInput : projectInput.rigInput;
    const auto rigInput = assignedRigInput < inputs ? assignedRigInput : -1;
    if (inputs > 0)
    {
        const auto* source = channels.getReadPointer(std::max(0, rigInput));
        signals.push(SignalCapture::Source::input, source,
                      rigInput < 0 && inputs > 1 ? channels.getReadPointer(1) : nullptr, buffer.getNumSamples());
        if (practice)
            practice->tuner().push(source, buffer.getNumSamples());
    }
    const auto micEnabled = stereo && recorder && recorder->isMicrophoneInputEnabled();
    const float* micSamples = nullptr;
    if (micEnabled && !projectInput.routed && microphoneMonitor.getNumSamples() >= buffer.getNumSamples())
    {
        microphoneMonitor.copyFrom(0, 0, buffer, 1, 0, buffer.getNumSamples());
        micSamples = microphoneMonitor.getReadPointer(0);
    }
    // Redirect the single live rig only after the raw capture and monitor taps have read the device buffer.
    if (rigInput > 0)
        buffer.copyFrom(0, 0, channels, rigInput, 0, buffer.getNumSamples());
    // A mono input with an active aux bus can share channel 2 with the stereo output.
    // The engine reads each key sample before writing that output sample.
    if (stereo && ((inputs == 1 && keyChannels == 0) || micEnabled || rigInput >= 0))
        buffer.copyFrom(1, 0, buffer, 0, 0, buffer.getNumSamples());
    auto playback = routing.audioPlayback();
    const auto sceneBefore = sceneRevision.load(std::memory_order_acquire);
    auto primary = values();
    auto duplicates = duplicateValues();
    // Keep the parameter reads inside the revision check when a scene changes the switches as a group.
    std::atomic_thread_fence(std::memory_order_acquire);
    if ((sceneBefore & 1u) != 0 || sceneBefore != sceneRevision.load(std::memory_order_relaxed))
        applySceneSwitches(sceneTarget.read(), playback.chain.included, primary, duplicates);
    // A callback inside a Live recall must keep the old effect times and sends until the new route arrives.
    if (midiSwitches != nullptr && (presetBefore & 1u) == 0
        && presetBefore == presetRenderRevision.load(std::memory_order_relaxed))
        lastPresetRender = PresetRenderState { playback, primary, duplicates, bpm };
    else if (lastPresetRender)
    {
        playback = lastPresetRender->route;
        primary = lastPresetRender->primary;
        duplicates = lastPresetRender->duplicates;
        bpm = lastPresetRender->bpm;
    }
    effectiveTempo.store(static_cast<float>(bpm), std::memory_order_relaxed);
    const auto bypassRig = bypassed || midiBypass.load(std::memory_order_relaxed);
    if (recorder)
        recorder->captureRigAutomation(primary, duplicates, playback, bpm, bypassRig);
    if (auditioningDI)
    {
        buffer.clear();
        diPlayback->render(buffer, buffer.getNumSamples());
    }
    const auto stereoGuitarInput = auditioningDI ? stereo : inputs > 1 && !micEnabled && rigInput < 0;
    auto tap = recorder ? recorder->inputGainTap() : RigInputTap {};
    const bool fourOutputs = recorder && outputs == 4;
    const bool useCue = fourOutputs && projectPlayback->cueEnabled();
    // Input staging is complete. The project cue always owns the second pair while enabled.
    const bool pathMonitor = fourOutputs && !useCue && !auditioningProject && !auditioningDI;
    if (pathMonitor)
        tap.auxiliary = { channels.getWritePointer(2), channels.getWritePointer(3),
                          static_cast<std::size_t>(buffer.getNumSamples()) };
    engine.processRack(buffer.getWritePointer(0), stereo ? buffer.getWritePointer(1) : nullptr,
                       static_cast<std::size_t>(buffer.getNumSamples()), primary, duplicates,
                       playback, bpm, bypassRig, tap, stereoGuitarInput, key);
    bool monitorChanged = false;
    juce::AudioBuffer<float> headphones;
    juce::AudioBuffer<float>* cue = nullptr;
    if (recorder)
    {
        recorder->endBlock(buffer);
        // The raw taps, both rigs and input monitor staging have now consumed all device inputs.
        // Keep unassigned outputs silent even if the host supplied raw audio on the same channels.
        if (!pathMonitor)
            for (int ch = 2; ch < outputs; ++ch)
                channels.clear(ch, 0, channels.getNumSamples());
        if (useCue)
        {
            headphones.setDataToReferTo(channels.getArrayOfWritePointers() + 2, 2, channels.getNumSamples());
            cue = &headphones;
        }
        const auto arrangementActive = projectMode != ProjectPlayback::Mode::stopped;
        const auto wasAuditioning = !arrangementActive && !auditioningDI && takePlayback->isPlaying() && !capturesMonitor;
        auto auditioning = wasAuditioning;
        const auto loopMixed = renderStandaloneLoop(*midiSwitches, *looper, buffer, midi, auditioning, bpm, !arrangementActive && !auditioningDI);
        if (wasAuditioning && !auditioning)
            takePlayback->pause();
        // Apply project monitor faders after the Recorder and Looper taps, before the global monitor mute.
        bool mixed = !auditioning && !loopMixed && projectPlayback->mixInputMonitor(buffer, stereo, secondRig, recording.countInFrames, cue);
        if (auditioning)
        {
            practice->backingTrack().pause();
            takePlayback->render(buffer, buffer.getNumSamples());
            mixed = true;
        }
        else if (!arrangementActive && !auditioningDI)
        {
            auto& metronome = practice->metronome();
            const auto mix = [&](juce::AudioBuffer<float>& audio, int linkedFrames, double tempo, bool countIn = false,
                                 int firstSample = 0)
            {
                PracticeSession::BackingTap tap;
                if (!countIn && recording.capturesBackingTrack)
                    tap = [this](const juce::AudioBuffer<float>& music, int offset, int frames)
                    {
                        recorder->copyBacking(music, offset, frames);
                    };
                const auto backing = practice->mix(audio, linkedFrames, tap, micSamples != nullptr ? micSamples + firstSample : nullptr);
                if (!countIn && capturesMonitor)
                    recorder->endMonitorBlock(buffer);
                return metronome.mix(audio, tempo, countIn) || backing;
            };
            if (recording.countInFrames > 0)
            {
                if (recording.startsCountIn)
                    metronome.restart();
                juce::AudioBuffer<float> leadIn(buffer.getArrayOfWritePointers(), buffer.getNumChannels(),
                                                recording.countInFrames);
                mixed = mix(leadIn, 0, recording.countInTempo, true) || mixed;
                if (const auto frames = buffer.getNumSamples() - recording.countInFrames; frames > 0)
                {
                    juce::AudioBuffer<float> take(buffer.getArrayOfWritePointers(), buffer.getNumChannels(),
                                                  recording.countInFrames, frames);
                    mixed = mix(take, recording.linkedFrames, bpm, false, recording.countInFrames) || mixed;
                }
            }
            else
            {
                mixed = mix(buffer, recording.linkedFrames, bpm) || mixed;
            }
        }
        monitorChanged = mixed || loopMixed;
    }

    if (!bypassed && !isNonRealtime())
    {
        auto mainOutput = getBusBuffer(channels, false, 0);
        monitorChanged = comparisonPlayback.render(recorder ? buffer : mainOutput) || monitorChanged;
    }

    const auto frames = buffer.getNumSamples();
    if (recorder)
    {
        const auto muted = monitorMuted();
        monitorGain.setTargetValue(muted ? 0.0f : 1.0f);
        const auto fading = monitorGain.isSmoothing();
        // Apply the monitor mute after the recorder and looper have consumed the rig audio.
        if (fading)
        {
            juce::AudioBuffer<float> monitors(channels.getArrayOfWritePointers(), outputs, frames);
            monitorGain.applyGain(monitors, frames);
        }
        if (fourOutputs && muted && !fading)
        {
            channels.clear(2, 0, frames);
            channels.clear(3, 0, frames);
        }
        // During playback only an explicit armed monitor route may accompany the arrangement.
        if ((auditioningProject && !projectInput.routed) || (muted && !fading))
            buffer.clear();

        // The input mute controls live monitoring. Arrangement playback remains audible with the input muted.
        const auto projectSpan = recording.projectPreRollFrames + recording.projectFrames;
        bool renderedOverdub = false;
        if (projectMode != ProjectPlayback::Mode::stopped)
        {
            const auto overdub = projectMode == ProjectPlayback::Mode::overdub;
            if (overdub && recording.countInFrames > 0)
            {
                auto& metronome = practice->metronome();
                if (recording.startsCountIn)
                    metronome.restart();
                auto& destination = cue ? *cue : buffer;
                juce::AudioBuffer<float> leadIn(destination.getArrayOfWritePointers(), destination.getNumChannels(), recording.countInFrames);
                monitorChanged = metronome.mix(leadIn, recording.countInTempo, true, recording.countInMeter) || monitorChanged;
            }
            // Keep the lead-in and recorded range in one render when the punch starts inside this buffer.
            const auto result = projectPlayback->mix(buffer, overdub ? recording.countInFrames : 0,
                overdub ? projectSpan : frames, projectMode, &practice->metronome(), cue);
            renderedOverdub = overdub && result == ProjectPlayback::Mix::rendered && (recording.secondRigInput < 0 || secondRig != nullptr);
            monitorChanged = monitorChanged || result != ProjectPlayback::Mix::inactive;
        }
        if (projectSpan > 0 || recording.drainsProject)
            recorder->endProjectBlock(renderedOverdub);
        if (stereo && (projectMode != ProjectPlayback::Mode::stopped || projectInput.routed))
            projectPlayback->applyMonitorWidth(buffer);
        // Independent sends bypass the master limiter. Bound the final headphone sum at full scale.
        if (cue)
            for (int ch = 0; ch < 2; ++ch)
            {
                auto* samples = cue->getWritePointer(ch);
                for (int i = 0; i < frames; ++i)
                    samples[i] = std::isfinite(samples[i]) ? std::clamp(samples[i], -1.0f, 1.0f) : 0.0f;
            }
        monitorChanged = monitorChanged || auditioningProject || muted || fading;
    }
    if (monitorChanged)
    {
        monitorMeters[0].store({ buffer.getMagnitude(0, 0, frames), buffer.getRMSLevel(0, 0, frames) });
        monitorMeters[1].store(stereo ? MeterReading::Channel { buffer.getMagnitude(1, 0, frames),
                                                              buffer.getRMSLevel(1, 0, frames) }
                                      : MeterReading::Channel {});
    }
    monitorMixActive.store(monitorChanged, std::memory_order_relaxed);
    signals.push(SignalCapture::Source::output, buffer.getReadPointer(0),
                  stereo ? buffer.getReadPointer(1) : nullptr, buffer.getNumSamples());
    midi.clear();
}

void Processor::setMonitorMuted(bool muted) noexcept
{
    if (recorder)
        muteMonitor.store(muted, std::memory_order_relaxed);
}

MeterReading Processor::meters() const noexcept
{
    auto reading = engine.meters();
    if (monitorMixActive.load(std::memory_order_relaxed))
        reading.output = { monitorMeters[0].load(), monitorMeters[1].load() };
    return reading;
}

juce::AudioProcessorParameter* Processor::getBypassParameter() const
{
    return state.getParameter(parameters[index(Param::bypass)].id);
}

void Processor::setRigBypassed(bool bypassed)
{
    setParameterValue(Param::bypass, bypassed ? 1.0f : 0.0f);
}

Values Processor::values() const noexcept
{
    Values result {};
    for (std::size_t i = 0; i < result.size(); ++i)
        result[i] = rawParameters[i]->load(std::memory_order_relaxed);
    auto& model = result[index(Param::ampModel)];
    model = static_cast<float>(index(ampModelFromHost(model)));
    return result;
}

Values Processor::duplicateValues() const noexcept
{
    Values result {};
    for (std::size_t i = 0; i < result.size(); ++i)
        if (const auto* value = duplicateParameters[i])
            result[i] = value->load(std::memory_order_relaxed);
    auto& model = result[index(Param::ampModel)];
    model = static_cast<float>(index(ampModelFromHost(model)));
    return result;
}

void Processor::setValues(const Values& settings)
{
    const auto safe = bounded(settings);
    for (std::size_t i = 0; i < settings.size(); ++i)
        setParameterValue(static_cast<Param>(i), safe[i]);
}

void Processor::setDuplicateValues(const Values& settings)
{
    const auto safe = bounded(settings);
    forEachDuplicateParameter([this, &safe](Effect, Param id) { setParameterValue(id, safe[index(id)], true); });
}

void Processor::setParameterValue(Param id, float value, bool duplicate)
{
    auto& parameter = *state.getParameter(parameterKey(id, duplicate));
    const auto hostValue = id == Param::ampModel ? hostValueForAmpModel(ampModelFor(value)) : value;
    const auto normalized = parameter.convertTo0to1(hostValue);
    if (parameter.getValue() != normalized)
    {
        parameter.beginChangeGesture();
        parameter.setValueNotifyingHost(normalized);
        parameter.endChangeGesture();
    }
}

void Processor::resetRouting(const RackChain& chain, SlotMask resetTails, TailRecall recall, SlotMask spilloverEq)
{
    const auto changed = routing.state().chain != chain;
    setDuplicateValues(defaults());
    routing.restore(chain, resetTails, recall, spilloverEq);
    if (changed)
        routingChanged();
}

void Processor::applyRoutingTemplate(RoutingTemplate choice)
{
    const auto rig = routingTemplate(choice);
    const auto before = routing.state().chain;
    if (!routing.editGraph(before, rig.chain.editableGraph()) && routing.state().chain != rig.chain)
        return;
    for (auto bank = bankCount; bank < rigBankCount; ++bank)
    {
        requestAsset(rigAmpSlots[bank], {});
        selectCabinetModel(rigCabSlots[bank], CabinetModel::foundry, true);
        setKeepCabinetWithCapture(rigCabSlots[bank], false);
    }
    setValues(rig.first);
    setDuplicateValues(rig.second);
    for (auto slot : { Slot::amp, Slot::amp2 })
        if (rig.chain.contains(slot))
            selectAmpModel(slot, ampModelFor((isDuplicate(slot) ? rig.second : rig.first)[index(Param::ampModel)]));
    for (auto slot : { Slot::cabinet, Slot::cabinet2 })
        if (rig.chain.contains(slot))
            selectCabinetModel(slot, slot == Slot::cabinet2 ? CabinetModel::anvil : CabinetModel::foundry, true);
    routingChanged();
}

bool Processor::editGraph(const RackChain& expected, const PathGraph& edited)
{
    if (!routing.editGraph(expected, edited))
        return false;
    routingChanged();
    return true;
}

void Processor::moveEffect(Slot source, Slot target)
{
    if (routing.move(source, target))
        routingChanged();
}

void Processor::moveEffectToSection(Slot slot, ChainSection section)
{
    if (routing.moveToSection(slot, section))
        routingChanged();
}

void Processor::splitRoutingBefore(Slot slot)
{
    if (routing.splitBefore(slot))
        routingChanged();
}

void Processor::joinRouting()
{
    if (routing.makeSerial())
        routingChanged();
}

bool Processor::insertEffect(Slot effect, Slot anchor, SignalRouting::Placement placement)
{
    if (effectOf(effect) == Effect::guitarSynth && anchor == Slot::count)
    {
        const auto chain = routing.state().chain;
        const auto first = std::ranges::find_if(chain.order, [&chain](Slot slot) { return chain.contains(slot); });
        if (first != chain.order.end())
        {
            anchor = *first;
            placement = SignalRouting::Placement::before;
        }
    }
    if (!routing.insert(effect, anchor, placement))
        return false;
    setEffectEnabled(effect, true);
    routingChanged();
    return true;
}

bool Processor::replaceEffect(Slot source, Slot target)
{
    if (!routing.replace(source, target))
        return false;
    setEffectEnabled(target, true);
    routingChanged();
    return true;
}

bool Processor::duplicateEffect(Slot source)
{
    const auto effect = effectOf(source);
    const auto destination = duplicateSlot(effect);
    const auto current = routing.state().chain;
    if (destination == Slot::count || !current.contains(source) || current.contains(destination))
        return false;
    if (!routing.insert(destination, source))
        return false;
    copySlotSettings(source);
    routingChanged();
    return true;
}

void Processor::copySlotSettings(Slot source)
{
    const auto effect = effectOf(source);
    const auto destination = duplicateSlot(effect);
    if (source != primarySlot(effect) || destination == Slot::count)
        return;
    const auto controls = values();
    for (const auto param : effectPresetParameters(effect))
        setParameterValue(param, controls[index(param)], true);
    const auto enabled = effectSwitches[static_cast<std::size_t>(effect)];
    setParameterValue(enabled, controls[index(enabled)], true);
    if (effect == Effect::cabinet)
        engine.keepCabinetWithCapture(destination, keepsCabinetWithCapture(source));
    if (supportsAsset(effect))
    {
        juce::File file;
        CabinetVoicing cabinet;
        NamA2Size size;
        {
            const std::scoped_lock lock(assets);
            const auto& original = assetFor(source);
            file = original.file;
            cabinet = original.cabinet;
            size = original.a2Size;
        }
        loadAsset(destination, std::move(file), true, cabinet, size);
    }
}

void Processor::removeEffect(Slot effect)
{
    if (routing.remove(effect))
        routingChanged();
}

void Processor::triggerEffectFootswitch(Slot slot)
{
    if (effectOf(slot) == Effect::freeze)
    {
        if (!routing.state().chain.contains(slot))
            return;
        const auto duplicate = isDuplicate(slot);
        const auto position = index(Param::freezeHold);
        const auto* hold = duplicate ? duplicateParameters[position] : rawParameters[position];
        setParameterValue(Param::freezeHold, hold->load(std::memory_order_relaxed) < 0.5f ? 1.0f : 0.0f, duplicate);
        return;
    }
    setEffectEnabled(slot, !effectEnabled(slot));
}

void Processor::setEffectEnabled(Slot effect, bool enabled)
{
    if (routing.state().chain.contains(effect))
        setParameterValue(effectSwitches[static_cast<std::size_t>(effectOf(effect))],
                          enabled ? 1.0f : 0.0f, isDuplicate(effect));
}

bool Processor::effectEnabled(Slot slot) const noexcept
{
    if (index(slot) >= slotCount)
        return false;
    const auto param = index(effectSwitches[static_cast<std::size_t>(effectOf(slot))]);
    const auto& live = isDuplicate(slot) ? duplicateParameters : rawParameters;
    return live[param]->load(std::memory_order_relaxed) >= 0.5f;
}

AmpModel Processor::ampModel(Slot slot) const noexcept
{
    const auto& live = isDuplicate(slot) ? duplicateParameters : rawParameters;
    return ampModelFromHost(live[index(Param::ampModel)]->load(std::memory_order_relaxed));
}

void Processor::selectAmpModel(Slot slot, AmpModel model)
{
    if (effectOf(slot) != Effect::amp)
        return;
    setParameterValue(Param::ampModel, static_cast<float>(index(model)), isDuplicate(slot));
    requestAsset(slot, {});
}

std::string Processor::exportEffectPreset(Slot slot) const
{
    if (!routing.state().chain.contains(slot))
        return {};
    const auto effect = effectOf(slot);
    const auto& live = isDuplicate(slot) ? duplicateParameters : rawParameters;
    EffectPreset preset { effect };
    const auto ids = effectPresetParameters(effect);
    for (std::size_t i = 0; i < ids.size(); ++i)
        preset.settings[i] = ids[i] == Param::ampModel ? static_cast<float>(index(ampModel(slot)))
                                                       : live[index(ids[i])]->load(std::memory_order_relaxed);
    return encodeEffectPreset(preset);
}

bool Processor::importEffectPreset(Slot slot, std::string_view text)
{
    const auto effect = effectOf(slot);
    const auto preset = decodeEffectPreset(text);
    if (!preset || preset->effect != effect || !routing.state().chain.contains(slot))
        return false;
    const auto ids = effectPresetParameters(effect);
    for (std::size_t i = 0; i < ids.size(); ++i)
        setParameterValue(ids[i], preset->settings[i], isDuplicate(slot));
    return true;
}

void Processor::undoRouting()
{
    if (routing.undo())
        routingChanged();
}

void Processor::redoRouting()
{
    if (routing.redo())
        routingChanged();
}
void Processor::setLocalTempo(double bpm) noexcept
{
    if (std::isfinite(bpm))
    {
        const auto tempo = static_cast<float>(std::clamp(bpm, minimumTempo, maximumTempo));
        localTempo.store(tempo, std::memory_order_relaxed);
        effectiveTempo.store(tempo, std::memory_order_relaxed);
    }
}

void Processor::tapLocalTempo(double milliseconds) noexcept
{
    if (wrapperType == wrapperType_Standalone)
        if (const auto tempo = tempoFromTap(milliseconds, lastTempoTap))
            setLocalTempo(*tempo);
}

double Processor::displayTempo() const noexcept { return effectiveTempo.load(std::memory_order_relaxed); }

/// Retain the asset files and their source stamps for an offline render that can outlive the current Studio rig.
static void attachReampAssets(ReampRig& rig, std::array<TakeAssetEvent, rigAssetKeys.size()> sources)
{
    for (auto& source : sources)
        if (source.source != juce::File {})
        {
            source.sourceBytes = source.source.getSize();
            source.sourceModified = source.source.getLastModificationTime();
            rig.dependencies.push_back(source.source);
        }
    rig.assetsUnchanged = [sources] { return std::ranges::all_of(sources, &TakeAssetEvent::sourceMatches); };
    rig.prepareAssets = [sources = std::move(sources), mode = rig.convolution](int sampleRate)
    {
        Engine::RigAssets prepared;
        for (const auto& source : sources)
        {
            if (source.source == juce::File {} && source.cabinet == CabinetVoicing {})
                continue;
            if (!source.sourceMatches())
                throw std::runtime_error("A rig audio asset changed or is unavailable. Reload it and try again.");
            prepareAsset(source.slot, source.source, sampleRate, source.cabinet, mode, source.a2Size).storeIn(prepared, source.slot);
            if (!source.sourceMatches())
                throw std::runtime_error("A rig audio asset changed while loading. Reload it and try again.");
        }
        return prepared;
    };
    rig.applyAsset = [mode = rig.convolution](Engine& destination, const TakeAssetEvent& event, int sampleRate)
    {
        prepareAsset(event.slot, event.source, sampleRate, event.cabinet, mode, event.a2Size).publish(destination, event.slot);
    };
}

ReampRig Processor::snapshotReampRig(bool includeInactiveAssets) const
{
    ReampRig rig;
    rig.playback.chain = routing.state().chain;
    rig.primary = values();
    rig.duplicates = duplicateValues();
    rig.primary[index(Param::freezeHold)] = rig.duplicates[index(Param::freezeHold)] = 0.0f;
    rig.tempo = displayTempo();
    rig.cabinetOverrides = engine.cabinetOverrides();
    rig.midiBypass = midiBypass.load(std::memory_order_relaxed);

    std::array<TakeAssetEvent, rigAssetKeys.size()> sources;
    {
        const std::scoped_lock lock(assets);
        rig.convolution = cabinetMode.active;
        for (std::size_t i = 0; i < sources.size(); ++i)
        {
            const auto slot = rigAssetKeys[i].slot;
            const auto& controls = isDuplicate(slot) ? rig.duplicates : rig.primary;
            const auto effect = static_cast<std::size_t>(assetEffect(slot));
            const bool disabled = assetBank(slot) < bankCount && controls[index(effectSwitches[effect])] <= 0.5f;
            if (!includeInactiveAssets && (!rig.playback.chain.usesAsset(slot) || disabled))
                continue;
            const auto& asset = assetFor(slot);
            if (asset.loading)
                throw std::runtime_error("Wait for the rig's audio assets to finish loading.");
            rig.assetRevisions[index(slot)] = asset.request;
            if (slot == Slot::amp)
                rig.primaryAmpCaptured = asset.active;
            if (slot == Slot::cabinet)
            {
                rig.primaryCabinet = asset.cabinet;
                rig.primaryCabinetCustom = asset.active;
            }
            sources[i] = { 0, slot, asset.active ? asset.file : juce::File {}, asset.cabinet, 0, {},
                           asset.active ? asset.a2Size : NamA2Size::standard };
        }
    }
    attachReampAssets(rig, std::move(sources));
    return rig;
}

std::optional<ReampRig> Processor::decodeReampRig(const juce::MemoryBlock& state, bool replayAutomation)
{
    if (state.getSize() > static_cast<std::size_t>(rigPresetByteLimit))
        return std::nullopt;
    ReampRig rig;
    ReampDecode decode { rig, replayAutomation };
    if (!readState(state.getData(), static_cast<int>(state.getSize()), StateUse::validate, {}, nullptr, &decode))
        return std::nullopt;
    return rig;
}

bool Processor::rigAssetsPreparing() const
{
    const auto chain = routing.state().chain;
    const std::scoped_lock lock(assets);
    return (cabinetMode.selected != cabinetMode.active && (chain.contains(Slot::cabinet) || chain.contains(Slot::cabinet2)))
        || std::ranges::any_of(rigAssetKeys, [&](const auto& key) { return chain.usesAsset(key.slot) && assetFor(key.slot).loading; });
}

bool Processor::applyRankedToneRig(const ReampRig& measured, const ToneRigCandidate& candidate)
{
    const auto isCurrent = [&]
    {
        return measured.sameSettingsAs(snapshotReampRig()) && (!measured.assetsUnchanged || measured.assetsUnchanged());
    };
    if (!measured.hasPrimaryCircuitAmp() || !measured.hasPrimaryModeledCabinet()
        || index(candidate.amp) >= ampModelNames.size() || index(candidate.cabinet) >= cabinetModels.size()
        || !isCurrent())
        return false;

    const auto replaceCabinet = candidate.cabinet != measured.primaryCabinet.model;
    const CabinetVoicing voicing { candidate.cabinet };
    double sampleRate;
    {
        const std::scoped_lock lock(assets);
        sampleRate = rate;
    }
    PreparedAsset prepared;
    if (replaceCabinet)
        prepared = prepareAsset(Slot::cabinet, {}, sampleRate > 0 ? sampleRate : 48000.0, voicing, measured.convolution);
    if (!isCurrent())
        return false;

    {
        const juce::ScopedLock callbackLock(getCallbackLock());
        {
            const std::scoped_lock lock(assets);
            auto& cabinet = assetFor(Slot::cabinet);
            if (rate != sampleRate || cabinetMode.active != measured.convolution
                || cabinet.request != measured.assetRevisions[index(Slot::cabinet)]
                || assetFor(Slot::amp).request != measured.assetRevisions[index(Slot::amp)])
                return false;
            if (replaceCabinet)
            {
                if (rate > 0)
                {
                    prepared.publish(engine, Slot::cabinet);
                    if (recorder)
                        recorder->noteRigAsset(Slot::cabinet, {}, voicing);
                }
                cabinet = { {}, std::move(prepared.title), voicing, {}, cabinet.request + 1 };
            }
        }
        setParameterValue(Param::ampModel, static_cast<float>(index(candidate.amp)));
    }
    if (replaceCabinet)
        triggerAsyncUpdate();
    return true;
}

juce::String Processor::presetName() const
{
    const std::scoped_lock lock(assets);
    return name;
}

void Processor::setPresetName(juce::String preset)
{
    setPresetIdentity(std::move(preset), {}, {});
}

std::optional<PresetReference> Processor::activePresetReference() const
{
    const std::scoped_lock lock(assets);
    return presetSource;
}

void Processor::setPresetIdentity(juce::String preset, PresetMetadata metadata, std::optional<PresetReference> source,
                                  LiveScenes restoredScenes)
{
    const std::scoped_lock lock(assets);
    name = preset.substring(0, 100);
    presetMetadata = std::move(metadata);
    presetSource = std::move(source);
    scenes = std::move(restoredScenes);
    recalledProgram.store(-1, std::memory_order_relaxed);
}

/** Recall a factory rig on the message thread with its cabinet voicing and optional A/B effect switch. */
bool Processor::selectFactoryPreset(std::size_t index)
{
    if (index >= factoryCatalog.size())
        return false;

    const auto& selected = factoryCatalog[index];
    const auto route = presetRack(selected);
    const auto tails = planLivePresetTails(route, { selected.values, defaults() },
                                          localTempo.load(std::memory_order_relaxed));
    const PresetRenderUpdate renderUpdate(presetRenderRevision, midiSwitches != nullptr && midiSwitches->isLiveEnabled());
    setValues(selected.values);
    const auto id = juce::String::fromUTF8(selected.id);
    LiveScenes factoryScenes;
    if (selected.liveSceneSwitch)
    {
        // The scenes only capture this slot so other footswitch changes can survive scene recall.
        const auto slot = slotBit(primarySlot(*selected.liveSceneSwitch));
        factoryScenes.slots[0] = LiveScene { slot, {} };
        factoryScenes.slots[1] = LiveScene { slot, slot };
        factoryScenes.selected = param(selected.values, effectSwitches[static_cast<std::size_t>(*selected.liveSceneSwitch)])
            >= 0.5f ? 1u : 0u;
    }
    setPresetIdentity(juce::String::fromUTF8(selected.name), {}, id, std::move(factoryScenes));
    if (index < MidiPresetPrograms::firstUserProgram)
        recalledProgram.store(static_cast<int>(index), std::memory_order_relaxed);
    resetRouting(route, tails.reset, presetTailRecall(), tails.equalizers);
    for (const auto slot : { Slot::cabinet, Slot::cabinet2 })
        setKeepCabinetWithCapture(slot, false);
    if (ampModelFor(param(selected.values, Param::ampModel)) != AmpModel::vesper)
        requestAsset(Slot::amp, {});
    const auto currentCabinet = assetStatus(Slot::cabinet);
    if ((!selected.chain.empty() && !selected.preserveCustomCabinet) || selected.cabinet != CabinetModel::foundry
        || (param(selected.values, Param::cabOn) >= 0.5f && !currentCabinet.custom))
    {
        const std::scoped_lock lock(assets);
        loadAssetLocked(Slot::cabinet, {}, false, CabinetVoicing { selected.cabinet, selected.microphone });
    }
    rememberPreset(id);
    return true;
}

bool Processor::assignMidiPreset(int program, const juce::File& file)
{
    if (!midiPresets || !MidiPresetPrograms::isUserProgram(program)
        || !validatePresetFile(file) || !midiPresets->assign(program, file))
        return false;
    failedMidiPreset.clear();
    return true;
}

bool Processor::recallMidiPreset(int program)
{
    if (!midiPresets || program < 0 || program >= MidiPresetPrograms::programCount)
        return false;
    if (program < MidiPresetPrograms::firstUserProgram)
    {
        if (!selectFactoryPreset(static_cast<std::size_t>(program)))
            return false;
        failedMidiPreset.clear();
        return true;
    }
    const auto file = midiPresets->file(program);
    if (file == juce::File {})
        return false;
    if (!importPresetFile(file))
    {
        failedMidiPreset = "Program " + juce::String(program) + " could not open " + file.getFileName() + ".";
        return false;
    }
    recalledProgram.store(program, std::memory_order_relaxed);
    failedMidiPreset.clear();
    return true;
}

void Processor::clearMidiPreset(int program)
{
    if (midiPresets)
        midiPresets->clear(program);
    failedMidiPreset.clear();
}

void Processor::getStateInformation(juce::MemoryBlock& destination)
{
    juce::XmlElement root("CyfrinTone");
    auto version = cabinetModelVersion;
    const auto chain = routing.state().chain;
    root.setAttribute("modules", juce::String(SignalRouting::encodeMembership(chain.included)));
    root.setAttribute("tempo", static_cast<double>(localTempo.load(std::memory_order_relaxed)));
    const auto overrides = engine.cabinetOverrides();
    {
        const std::scoped_lock lock(assets);
        root.setAttribute("name", name);
        presetMetadata.write(root);
        scenes.write(root);
        for (const auto& key : rigAssetKeys)
        {
            if (assetBank(key.slot) >= bankCount && !chain.graph.active())
                continue;
            const auto& asset = assetFor(key.slot);
            root.setAttribute(key.attribute, asset.file.getFullPathName());
            if (assetEffect(key.slot) == Effect::amp && asset.a2Size == NamA2Size::nano)
            {
                version = std::max(version, a2SizeVersion);
                root.setAttribute(a2SizeAttribute(key.slot), "nano");
            }
            if (assetEffect(key.slot) != Effect::cabinet)
                continue;
            if ((overrides & (1u << assetBank(key.slot))) != 0)
            {
                version = std::max(version, cabinetOverrideVersion);
                root.setAttribute(cabinetOverrideAttribute(key.slot), 1);
            }
            if (asset.cabinet.model != CabinetModel::foundry)
                root.setAttribute(cabinetModelAttribute(key.slot), cabinetModels[index(asset.cabinet.model)].id);
            if (asset.cabinet.model == CabinetModel::redvale)
                version = std::max(version, redvaleChannelVersion);
            if (asset.cabinet.microphone != CabinetMicrophone::factory)
            {
                version = std::max(version, cabinetMicrophoneVersion);
                root.setAttribute(cabinetMicrophoneAttribute(key.slot), cabinetMicrophones[index(asset.cabinet.microphone)].id);
            }
            if (const auto microphone = asset.cabinet.blendMicrophone)
            {
                version = std::max(version, cabinetBlendVersion);
                root.setAttribute(cabinetBlendMicrophoneAttribute(key.slot), cabinetMicrophones[index(*microphone)].id);
            }
            const auto writePosition = [&](CabinetMic target, CabinetMicAdjustment adjustment)
            {
                if (adjustment == CabinetMicAdjustment {})
                    return;
                version = std::max(version, cabinetMicPositionVersion);
                root.setAttribute(cabinetMicAdjustmentAttribute(key.slot, target),
                                  juce::String(encodeCabinetMicAdjustment(adjustment)));
            };
            writePosition(CabinetMic::first, asset.cabinet.primaryAdjustment);
            writePosition(CabinetMic::second, asset.cabinet.secondaryAdjustment);
            if (requiresExpandedCabinetMicrophones(asset.cabinet.model, asset.cabinet.microphone)
                || (asset.cabinet.blendMicrophone && (asset.cabinet.model != CabinetModel::crossbeam
                    || requiresExpandedCabinetMicrophones(asset.cabinet.model, *asset.cabinet.blendMicrophone))))
                version = std::max(version, expandedCabinetMicrophoneVersion);
        }
        if (cabinetMode.selected != CabinetConvolution::standard)
        {
            version = std::max(version, cabinetConvolutionVersion);
            root.setAttribute("cabinetConvolution", cabinetConvolutionInfo(cabinetMode.selected).id);
        }
    }
    const auto snapshot = values();
    const auto copies = duplicateValues();
    const auto hasEditedValue = [&](Param control)
    {
        const auto i = index(control);
        const auto& parameter = parameters[i];
        // Ignore roundoff from converting the default through a normalized host value.
        const auto tolerance = 0.5f * parameter.step;
        return std::abs(snapshot[i] - parameter.initial) > tolerance
            || (duplicateParameters[i] != nullptr && std::abs(copies[i] - parameter.initial) > tolerance);
    };
    for (const auto& [control, introduced] : cabinetControlIntroductions)
        if (hasEditedValue(control))
            version = std::max(version, introduced);
    for (const auto control : namCalibrationParams)
        if (hasEditedValue(control))
            version = std::max(version, captureCalibrationVersion);
    for (const auto& strip : branchMixerControls)
        if (std::ranges::any_of(strip, hasEditedValue))
            version = std::max(version, branchMixerVersion);
    if (hasEditedValue(Param::abyMode))
        version = std::max(version, abyVersion);
    for (const auto& [effect, introduced] : recentRackAdditions)
    {
        const auto primary = primarySlot(effect);
        const auto duplicate = duplicateSlot(effect);
        if (chain.contains(primary) || chain.contains(duplicate)
            || chain.order[index(primary)] != primary || chain.order[index(duplicate)] != duplicate)
            version = std::max(version, introduced);
        forEachEffectParameter(effect, [&](Param control)
        {
            if (control != Param::freezeHold && hasEditedValue(control))
                version = std::max(version, introduced);
        });
    }
    if (hasEditedValue(Param::expanderKnee))
        version = std::max(version, noiseControlVersion);
    if (hasEditedValue(Param::driveOversampling))
        version = std::max(version, driveOversamplingVersion);
    if (hasEditedValue(Param::ampOversampling))
        version = std::max(version, ampOversamplingVersion);
    if (std::ranges::any_of(selectableDriveOversampling, [&](const auto& item) { return hasEditedValue(item.second); }))
        version = std::max(version, selectableDriveOversamplingVersion);
    if (ampModelFor(param(snapshot, Param::ampModel)) == AmpModel::redvale
        || ampModelFor(param(copies, Param::ampModel)) == AmpModel::redvale
        || std::ranges::any_of(ampModelControls, [&](const auto& item)
           { return item.first >= Param::redvaleNormalGain && hasEditedValue(item.first); }))
        version = std::max(version, redvaleChannelVersion);
    if (hasEditedValue(Param::pingPongPairs))
        version = std::max(version, pingPongPairsVersion);
    if (hasEditedValue(Param::pingPongDottedQuarter))
        version = std::max(version, pingPongDottedQuarterVersion);
    if (hasEditedValue(Param::redvaleChorusWide))
        version = std::max(version, redvaleChorusWideVersion);
    if (chain.graph.active())
    {
        version = pathGraphVersion;
        root.setAttribute("pathGraph", juce::String::fromUTF8(chain.graph.encode().c_str()));
    }
    root.setAttribute("version", version);
    root.setAttribute("parallel", static_cast<int>(chain.parallel.encode(parallelFieldBits(version))));
    const auto [encodedSlots, parameterLimit] = layoutForVersion(version);
    root.setAttribute("rackOrder", juce::String(SignalRouting::encodeRack(chain.order, encodedSlots)));
    for (std::size_t i = 0; i < parameterLimit; ++i)
    {
        if (i == index(Param::freezeHold))
            continue;
        auto* child = root.createNewChildElement("Parameter");
        child->setAttribute("id", parameters[i].id);
        child->setAttribute("value", static_cast<double>(snapshot[i]));
    }
    forEachDuplicateParameter([&root, &copies, parameterLimit](Effect effect, Param id)
    {
        if (id == Param::freezeHold || index(id) >= parameterLimit)
            return;
        auto* child = root.createNewChildElement("Parameter");
        child->setAttribute("id", parameterId(duplicateSlot(effect), id));
        child->setAttribute("value", static_cast<double>(copies[index(id)]));
    });
    copyXmlToBinary(root, destination);
}

bool Processor::importPresetFile(const juce::File& file)
{
    if (!readPresetFile(file, StateUse::apply))
        return false;
    rememberPreset(file);
    return true;
}

void Processor::rememberPreset(const RecentPresets::Entry& entry)
{
    if (presetHistory && presetHistory->remember(entry).wasOk())
        historyRevision.fetch_add(1, std::memory_order_relaxed);
}

bool Processor::validatePresetFile(const juce::File& file)
{
    return readPresetFile(file, StateUse::validate);
}

bool Processor::readPresetFile(const juce::File& file, StateUse use, LivePresetPreload::Plan* plan)
{
    if (!hasRigPresetExtension(file.getFileName()))
        return false;
    juce::FileInputStream input(file);
    if (!input.openedOk())
        return false;
    const auto size = input.getTotalLength();
    if (size < 8 || size > rigPresetByteLimit)
        return false;
    juce::MemoryBlock data(static_cast<std::size_t>(size));
    const auto bytes = input.read(data.getData(), static_cast<int>(size));
    return bytes == size && input.isExhausted() && readState(data.getData(), bytes, use, file, plan);
}

bool Processor::importState(const void* data, int bytes)
{
    return readState(data, bytes, StateUse::apply);
}

bool Processor::readState(const void* data, int bytes, StateUse use, std::optional<PresetReference> source,
                          LivePresetPreload::Plan* plan, ReampDecode* decode)
{
    if (data == nullptr || bytes < 8 || bytes > rigPresetByteLimit)
        return false;
    const auto document = getXmlFromBinary(data, bytes);
    if (document == nullptr || !document->hasTagName("CyfrinTone"))
        return false;
    const auto version = document->getIntAttribute("version");
    if (version < 1 || version > stateVersion)
        return false;
    const auto* sourceFile = source ? std::get_if<juce::File>(&*source) : nullptr;
    if (resolvePortableRigReferences(*document, sourceFile != nullptr ? *sourceFile : juce::File {}).failed())
        return false;
    auto convolution = CabinetConvolution::standard;
    if (document->hasAttribute("cabinetConvolution"))
    {
        const auto id = document->getStringAttribute("cabinetConvolution");
        const auto found = std::find_if(cabinetConvolutionModes.begin(), cabinetConvolutionModes.end(),
                                       [&id](const auto& info) { return id == info.id; });
        if (version < cabinetConvolutionVersion || found == cabinetConvolutionModes.end())
            return false;
        convolution = found->mode;
    }
    const auto chain = readRouting(*document, version);
    if (!chain || document->getNumChildElements() > static_cast<int>(2 * parameterCount))
        return false;
    std::array restored { defaults(), defaults() };
    std::array<std::array<bool, parameterCount>, 2> seen {};
    const auto parameterLimit = layoutForVersion(version).parameterLimit;
    for (const auto* child : document->getChildIterator())
    {
        if (!child->hasTagName("Parameter") || !child->hasAttribute("value") || child->getNumChildElements() != 0)
            return false;
        auto id = child->getStringAttribute("id");
        const auto copy = id.endsWith("_2");
        if (copy)
            id = id.dropLastCharacters(2);
        const auto found = std::find_if(parameters.begin(), parameters.end(), [&id](const Parameter& info) { return id == info.id; });
        if (found == parameters.end())
            return false;
        const auto position = static_cast<std::size_t>(found - parameters.begin());
        const auto bank = copy ? 1u : 0u;
        if (position == index(Param::freezeHold) || seen[bank][position] || position >= parameterLimit
            || (copy && (version < 3 || duplicateParameters[position] == nullptr)))
            return false;
        const auto numeric = child->getStringAttribute("value");
        if (numeric.isEmpty() || numeric.containsOnly("0123456789.+-eE") == false)
            return false;
        restored[bank][position] = static_cast<float>(numeric.getDoubleValue());
        seen[bank][position] = true;
    }
    std::array<juce::File, rigAssetKeys.size()> assetFiles;
    std::array<CabinetVoicing, rigAssetKeys.size()> assetCabinets {};
    std::array<NamA2Size, rigAssetKeys.size()> assetSizes {};
    unsigned cabinetOverrides = 0;
    for (std::size_t i = 0; i < rigAssetKeys.size(); ++i)
    {
        const auto& key = rigAssetKeys[i];
        if (assetBank(key.slot) >= bankCount && version < key.firstVersion)
            continue;
        const auto path = version < key.firstVersion ? juce::String {} : document->getStringAttribute(key.attribute);
        if (path.length() > 4096 || (path.isNotEmpty() && !juce::File::isAbsolutePath(path)))
            return false;
        if (path.isNotEmpty())
            assetFiles[i] = juce::File(path);
        if (assetEffect(key.slot) == Effect::amp && document->hasAttribute(a2SizeAttribute(key.slot)))
        {
            if (version < a2SizeVersion || path.isEmpty() || document->getStringAttribute(a2SizeAttribute(key.slot)) != "nano")
                return false;
            assetSizes[i] = NamA2Size::nano;
        }
        if (assetEffect(key.slot) != Effect::cabinet)
            continue;
        if (const auto attribute = cabinetOverrideAttribute(key.slot); document->hasAttribute(attribute))
        {
            const auto value = document->getStringAttribute(attribute);
            if (version < cabinetOverrideVersion || (value != "0" && value != "1"))
                return false;
            if (value == "1")
                cabinetOverrides |= 1u << assetBank(key.slot);
        }
        auto& cabinet = assetCabinets[i];
        if (version >= cabinetModelVersion && document->hasAttribute(cabinetModelAttribute(key.slot)))
        {
            const auto id = document->getStringAttribute(cabinetModelAttribute(key.slot));
            const auto model = cabinetModelForId(id.toRawUTF8());
            if (!model || path.isNotEmpty())
                return false;
            cabinet.model = *model;
        }
        if (version >= cabinetMicrophoneVersion && document->hasAttribute(cabinetMicrophoneAttribute(key.slot)))
        {
            const auto id = document->getStringAttribute(cabinetMicrophoneAttribute(key.slot));
            const auto microphone = cabinetMicrophoneForId(id.toRawUTF8());
            if (!microphone || path.isNotEmpty() || !supportsCabinetMicrophone(cabinet.model, *microphone)
                || (version < expandedCabinetMicrophoneVersion
                    && requiresExpandedCabinetMicrophones(cabinet.model, *microphone)))
                return false;
            cabinet.microphone = *microphone;
        }
        if (document->hasAttribute(cabinetBlendMicrophoneAttribute(key.slot)))
        {
            const auto id = document->getStringAttribute(cabinetBlendMicrophoneAttribute(key.slot));
            const auto microphone = cabinetMicrophoneForId(id.toRawUTF8());
            if (version < cabinetBlendVersion || !microphone || path.isNotEmpty()
                || !supportsCabinetMicrophone(cabinet.model, *microphone)
                || (version < expandedCabinetMicrophoneVersion && (cabinet.model != CabinetModel::crossbeam
                    || requiresExpandedCabinetMicrophones(cabinet.model, *microphone))))
                return false;
            cabinet.blendMicrophone = *microphone;
        }
        const auto readPosition = [&](CabinetMic target, std::optional<CabinetMicrophone> microphone,
                                      CabinetMicAdjustment& adjustment)
        {
            const auto* attribute = cabinetMicAdjustmentAttribute(key.slot, target);
            if (!document->hasAttribute(attribute))
                return true;
            if (version < cabinetMicPositionVersion || path.isNotEmpty() || !microphone
                || *microphone == CabinetMicrophone::factory)
                return false;
            const auto parsed = decodeCabinetMicAdjustment(document->getStringAttribute(attribute).toStdString(),
                                                           cabinet.model, *microphone);
            if (!parsed)
                return false;
            adjustment = *parsed;
            return true;
        };
        if (!readPosition(CabinetMic::first, cabinet.microphone, cabinet.primaryAdjustment)
            || !readPosition(CabinetMic::second, cabinet.blendMicrophone, cabinet.secondaryAdjustment))
            return false;
    }
    if (use == StateUse::validate)
    {
        if (decode != nullptr)
        {
            auto& rig = decode->rig;
            rig.playback.chain = *chain;
            rig.primary = bounded(restored[0]);
            rig.duplicates = bounded(restored[1]);
            const auto tempo = document->getDoubleAttribute("tempo", defaultTempo);
            rig.tempo = std::isfinite(tempo) ? std::clamp(tempo, minimumTempo, maximumTempo) : defaultTempo;
            rig.convolution = convolution;
            rig.cabinetOverrides = cabinetOverrides;
            std::array<TakeAssetEvent, rigAssetKeys.size()> sources {};
            for (std::size_t i = 0; i < rigAssetKeys.size(); ++i)
            {
                const auto slot = rigAssetKeys[i].slot;
                if (!decode->replayAutomation && !chain->usesAsset(slot))
                    continue;
                if (slot == Slot::amp)
                    rig.primaryAmpCaptured = assetFiles[i] != juce::File {};
                if (slot == Slot::cabinet)
                {
                    rig.primaryCabinet = assetCabinets[i];
                    rig.primaryCabinetCustom = assetFiles[i] != juce::File {};
                }
                sources[i] = { 0, slot, assetFiles[i], assetCabinets[i], 0, {}, assetSizes[i] };
            }
            attachReampAssets(rig, std::move(sources));
        }
        if (plan != nullptr)
        {
            *plan = { convolution, {} };
            for (std::size_t i = 0; i < rigAssetKeys.size(); ++i)
            {
                const auto slot = rigAssetKeys[i].slot;
                if (chain->usesAsset(slot) && (assetFiles[i] != juce::File() || assetEffect(slot) == Effect::cabinet))
                    plan->sources.push_back({ slot, std::move(assetFiles[i]), assetCabinets[i], assetSizes[i] });
            }
        }
        return true;
    }
    const auto tempo = document->getDoubleAttribute("tempo", defaultTempo);
    const auto tailRecall = source.has_value() ? presetTailRecall() : TailRecall::none;
    SlotMask changingReverbs;
    if (tailRecall == TailRecall::carry)
    {
        const std::scoped_lock lock(assets);
        for (std::size_t i = 0; i < rigAssetKeys.size(); ++i)
        {
            const auto slot = rigAssetKeys[i].slot;
            if (effectOf(slot) != Effect::convolutionReverb)
                continue;
            const auto& asset = assetFor(slot);
            if (asset.file != assetFiles[i] || asset.loading || (!asset.active && assetFiles[i] != juce::File {}))
                changingReverbs |= slotBit(slot);
        }
    }
    const auto tails = source.has_value() ? planLivePresetTails(*chain, restored, tempo, changingReverbs) : LivePresetTailPlan {};
    const PresetRenderUpdate renderUpdate(presetRenderRevision, source.has_value() && midiSwitches != nullptr && midiSwitches->isLiveEnabled());
    setPresetIdentity(document->getStringAttribute("name", "Custom Rig"), PresetMetadata::read(*document),
                      std::move(source), LiveScenes::read(*document));
    setValues(restored[0]);
    setDuplicateValues(restored[1]);
    setLocalTempo(tempo);
    engine.setCabinetOverrides(cabinetOverrides);
    {
        const std::scoped_lock lock(assets);
        selectCabinetConvolutionLocked(convolution);
        for (std::size_t i = 0; i < rigAssetKeys.size(); ++i)
        {
            const auto slot = rigAssetKeys[i].slot;
            // Reloading a matching IR would replace the processor that is receiving the outgoing branch return.
            if (index(slot) >= slotCount || !tails.keepReverbAssets.test(index(slot)))
                loadAssetLocked(slot, std::move(assetFiles[i]), true, assetCabinets[i], assetSizes[i]);
        }
    }
    routing.restore(*chain, tails.reset, tailRecall, tails.equalizers);
    reportLatency();
    return true;
}

void Processor::setStateInformation(const void* data, int bytes) { (void) importState(data, bytes); }

Processor::AssetState& Processor::assetFor(Slot slot) noexcept
{
    return slotAssets[assetGroup(slot)][assetBank(slot)];
}

const Processor::AssetState& Processor::assetFor(Slot slot) const noexcept
{
    return slotAssets[assetGroup(slot)][assetBank(slot)];
}

void Processor::requestAsset(Slot slot, juce::File chosen)
{
    if (supportsAsset(assetEffect(slot)))
        loadAsset(slot, std::move(chosen), false);
}

void Processor::selectA2Size(Slot slot, NamA2Size size)
{
    if (assetEffect(slot) != Effect::amp)
        return;
    const std::scoped_lock lock(assets);
    const auto& asset = assetFor(slot);
    if (asset.active && asset.canSelectA2Size && !asset.loading && asset.a2Size != size)
        loadAssetLocked(slot, asset.file, false, asset.cabinet, size);
}

void Processor::selectCabinetModel(Slot slot, CabinetModel model, bool resetMicrophone)
{
    if (assetEffect(slot) != Effect::cabinet || index(model) >= cabinetModels.size())
        return;
    const std::scoped_lock lock(assets);
    const auto& cabinet = assetFor(slot).cabinet;
    loadAssetLocked(slot, {}, false, !resetMicrophone && cabinet.model == model ? cabinet : CabinetVoicing{ model });
}

void Processor::selectCabinetMicrophone(Slot slot, CabinetMicrophone microphone)
{
    if (assetEffect(slot) != Effect::cabinet)
        return;
    const std::scoped_lock lock(assets);
    const auto& asset = assetFor(slot);
    if (asset.file == juce::File() && !asset.loading && supportsCabinetMicrophone(asset.cabinet.model, microphone))
    {
        auto cabinet = asset.cabinet;
        cabinet.microphone = microphone;
        cabinet.primaryAdjustment = {};
        loadAssetLocked(slot, {}, false, cabinet);
    }
}

void Processor::selectCabinetBlendMicrophone(Slot slot, std::optional<CabinetMicrophone> microphone)
{
    if (assetEffect(slot) != Effect::cabinet)
        return;
    const std::scoped_lock lock(assets);
    const auto& asset = assetFor(slot);
    if (asset.file == juce::File() && !asset.loading
        && (!microphone || supportsCabinetMicrophone(asset.cabinet.model, *microphone)))
    {
        auto cabinet = asset.cabinet;
        cabinet.blendMicrophone = microphone;
        cabinet.secondaryAdjustment = {};
        loadAssetLocked(slot, {}, false, cabinet);
    }
}

void Processor::selectCabinetMicAdjustment(Slot slot, CabinetMic target, CabinetModel model, CabinetMicrophone microphone,
                                           CabinetMicAdjustment adjustment)
{
    if (assetEffect(slot) != Effect::cabinet || microphone == CabinetMicrophone::factory
        || !validCabinetMicAdjustment(model, microphone, adjustment))
        return;
    const std::scoped_lock lock(assets);
    const auto& asset = assetFor(slot);
    const auto primary = target == CabinetMic::first;
    if (asset.file != juce::File() || asset.loading || asset.cabinet.model != model
        || (primary ? asset.cabinet.microphone != microphone : asset.cabinet.blendMicrophone != microphone))
        return;

    auto cabinet = asset.cabinet;
    auto& position = primary ? cabinet.primaryAdjustment : cabinet.secondaryAdjustment;
    if (position == adjustment)
        return;
    position = adjustment;
    loadAssetLocked(slot, {}, false, cabinet);
}

Processor::AssetStatus Processor::assetStatus(Slot slot) const
{
    const std::scoped_lock lock(assets);
    const auto& asset = assetFor(slot);
    return { asset.message, asset.active, asset.cabinet.model, asset.cabinet.microphone,
             asset.cabinet.blendMicrophone, asset.loading, asset.calibration, asset.a2Size, asset.canSelectA2Size,
             asset.cabinet.primaryAdjustment, asset.cabinet.secondaryAdjustment };
}

void Processor::loadAsset(Slot slot, juce::File file, bool restoring, CabinetVoicing cabinet, NamA2Size size)
{
    const std::scoped_lock lock(assets);
    loadAssetLocked(slot, std::move(file), restoring, cabinet, size);
}

void Processor::loadAssetLocked(Slot slot, juce::File file, bool restoring, CabinetVoicing cabinet, NamA2Size size)
{
    const auto factoryCabinet = assetEffect(slot) == Effect::cabinet && file == juce::File();
    auto& asset = assetFor(slot);
    if (file == juce::File() && file == asset.file && cabinet == asset.cabinet && !asset.active && !asset.loading
        && asset.message == factoryAssetTitle(slot, cabinet.model))
        return;
    const auto request = ++asset.request;
    if (restoring || factoryCabinet)
    {
        asset.file = file;
        asset.cabinet = cabinet;
        asset.a2Size = size;
    }
    if (factoryCabinet)
        asset.active = false;
    asset.loading = true;
    asset.message = preparingAssetTitle(slot);
    // Claim before queuing so a new Live lookahead cannot evict the asset for this recall.
    auto preloaded = livePreload != nullptr ? livePreload->claim({ slot, file, cabinet, size }, rate, cabinetMode.selected) : nullptr;
    assetWorker.addJob(std::function<void()>([this, slot, file = std::move(file), request, restoring, cabinet, size,
                                             preloaded = std::move(preloaded)]
    {
        updateAsset(slot, file, request, restoring, cabinet, size, preloaded);
    }));
}

void Processor::updateAsset(Slot slot, const juce::File& source, unsigned request, bool restoring, CabinetVoicing cabinet,
                            NamA2Size size, std::shared_ptr<LivePresetPreload::Claim> preloaded)
{
    auto& asset = assetFor(slot);
    const auto fallback = factoryAssetTitle(slot);
    try
    {
        for (;;)
        {
            double currentRate;
            CabinetConvolution mode;
            {
                const std::scoped_lock lock(assets);
                if (request != asset.request)
                    return;
                currentRate = rate;
                mode = cabinetMode.active;
            }
            auto cached = preloaded != nullptr ? preloaded->take(currentRate, mode) : std::optional<PreparedAsset>{};
            preloaded.reset();
            auto prepared = cached ? std::move(*cached)
                                   : prepareAsset(slot, source, currentRate > 0 ? currentRate : 48000.0, cabinet, mode, size);
            {
                // Lock in callback-then-assets order when an amp swap can change routing latency.
                std::optional<juce::ScopedLock> callbackLock;
                if (assetEffect(slot) == Effect::amp)
                    callbackLock.emplace(getCallbackLock());
                {
                    const std::scoped_lock lock(assets);
                    if (request != asset.request)
                        return;
                    if (rate != currentRate || (assetEffect(slot) == Effect::cabinet && mode != cabinetMode.active))
                        continue;
                    asset.calibration = prepared.calibration();
                    asset.canSelectA2Size = prepared.canSelectA2Size();
                    if (rate > 0)
                    {
                        prepared.publish(engine, slot);
                        if (recorder)
                            recorder->noteRigAsset(slot, source, cabinet, size);
                    }
                    asset.file = source;
                    asset.cabinet = cabinet;
                    asset.a2Size = size;
                    asset.active = source != juce::File();
                    asset.loading = false;
                    asset.message = std::move(prepared.title);
                }
                if (callbackLock && currentRate > 0)
                    reportLatency();
            }
            if (!restoring)
                triggerAsyncUpdate();
            return;
        }
    }
    catch (const std::exception& error)
    {
        const auto useFallback = restoring || (assetEffect(slot) == Effect::cabinet && source == juce::File());
        std::optional<juce::ScopedLock> callbackLock;
        if (useFallback && assetEffect(slot) == Effect::amp)
            callbackLock.emplace(getCallbackLock());
        {
            const std::scoped_lock lock(assets);
            if (request != asset.request)
                return;
            asset.loading = false;
            if (useFallback)
            {
                asset.active = false;
                asset.cabinet = {};
                asset.calibration = {};
                asset.canSelectA2Size = false;
                if (rate > 0)
                {
                    prepareAsset(slot, {}, rate, {}, cabinetMode.active).publish(engine, slot);
                    if (recorder)
                        recorder->noteRigAsset(slot, {}, {});
                }
            }
            asset.message = (useFallback ? fallback + juce::String::fromUTF8(" · ")
                                       : juce::String::fromUTF8("Import failed · "))
                            + juce::String(error.what());
        }
        if (callbackLock)
            reportLatency();
    }
}

Processor::CabinetModeStatus Processor::cabinetModeStatus() const
{
    const std::scoped_lock lock(assets);
    return cabinetMode;
}

bool Processor::keepsCabinetWithCapture(Slot slot) const noexcept
{
    return assetEffect(slot) == Effect::cabinet && (engine.cabinetOverrides() & (1u << assetBank(slot))) != 0;
}

void Processor::setKeepCabinetWithCapture(Slot slot, bool keep)
{
    if (assetEffect(slot) != Effect::cabinet || keep == keepsCabinetWithCapture(slot))
        return;
    engine.keepCabinetWithCapture(slot, keep);
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
}

void Processor::selectCabinetConvolution(CabinetConvolution mode)
{
    const std::scoped_lock lock(assets);
    selectCabinetConvolutionLocked(mode);
}

void Processor::selectCabinetConvolutionLocked(CabinetConvolution mode)
{
    if (cabinetMode.selected == mode)
        return;
    cabinetMode.selected = mode;
    cabinetMode.error = {};
    assetWorker.addJob(std::function<void()>([this, mode] { updateCabinetConvolution(mode); }));
}

void Processor::updateCabinetConvolution(CabinetConvolution mode)
{
    for (;;)
    {
        double sampleRate;
        std::array<AssetState, rigBankCount> sources;
        {
            const std::scoped_lock lock(assets);
            if (cabinetMode.selected != mode || cabinetMode.active == mode)
                return;
            sampleRate = rate;
            sources = slotAssets[assetGroup(Slot::cabinet)];
        }

        Engine::RigAssets::Cabinets replacement;
        juce::String error;
        try
        {
            if (sampleRate > 0)
                for (std::size_t i = 0; i < replacement.size(); ++i)
                    replacement[i] = prepareAsset(rigCabSlots[i], sources[i].file,
                                                  sampleRate, sources[i].cabinet, mode).cabinet;
        }
        catch (const std::exception& failure)
        {
            error = juce::String::fromUTF8(failure.what());
        }

        // A partition change also changes alignment. Swap all prepared cabinets
        // together while callbacks are excluded, then report the new latency.
        const juce::ScopedLock callbackLock(getCallbackLock());
        {
            const std::scoped_lock lock(assets);
            if (cabinetMode.selected != mode || cabinetMode.active == mode)
                return;
            const auto& current = slotAssets[assetGroup(Slot::cabinet)];
            if (rate != sampleRate || !std::equal(sources.begin(), sources.end(), current.begin(),
                    [](const AssetState& snapshot, const AssetState& asset) { return snapshot.request == asset.request; }))
                continue;
            if (error.isNotEmpty())
            {
                cabinetMode.selected = cabinetMode.active;
                cabinetMode.error = std::move(error);
                break;
            }
            if (rate > 0)
                engine.replaceCabinets(std::move(replacement), mode, { values(), duplicateValues() });
            cabinetMode.active = mode;
        }
        reportLatency();
        break;
    }
    triggerAsyncUpdate();
}

void Processor::routingChanged()
{
    const auto chain = routing.state().chain;
    for (const auto slot : { Slot::freeze, Slot::freeze2 })
        if (!chain.contains(slot))
            setParameterValue(Param::freezeHold, 0.0f, isDuplicate(slot));
    reportLatency();
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
}

void Processor::reportLatency()
{
    const juce::ScopedLock callbackLock(getCallbackLock());
    const auto key = index(Param::studioGateLookahead);
    const auto samples = static_cast<int>(engine.configuredLatency(routing.state().chain,
        rawParameters[key]->load(std::memory_order_relaxed) >= 0.5f,
        duplicateParameters[key]->load(std::memory_order_relaxed) >= 0.5f));
    displayedLatency.store(samples, std::memory_order_relaxed);
    setLatencySamples(samples);
}

void Processor::handleAsyncUpdate()
{
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
} // namespace cyfrin

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new cyfrin::Processor(cyfrin::RecentPresets {}); }
