#include "apps/plugin/Processor.h"

#include "features/effects/delay/DelayTiming.h"
#include "features/presets/EffectPreset.h"
#include "core/serialization/Wave.h"
#include "ui/screens/Editor.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

namespace cyfrin
{
namespace
{
constexpr int stateVersion = 55;
constexpr int cabinetModelVersion = 55;
// Existing DAW envelopes store normalized coordinates rather than circuit IDs.
constexpr std::array hostAmpOrder { AmpModel::vesper, AmpModel::juniper, AmpModel::loxley, AmpModel::fieldnote,
                                    AmpModel::orison, AmpModel::northwick, AmpModel::marlow, AmpModel::sterling,
                                    AmpModel::alder, AmpModel::crownline, AmpModel::trestle, AmpModel::ironwake, AmpModel::strata,
                                    AmpModel::rookwell, AmpModel::harbor };
constexpr std::array hostAmpPositions { 0.0f, 0.0625f, 0.125f, 0.25f, 0.3125f, 0.375f,
                                        0.4375f, 0.5f, 0.5625f, 0.625f, 0.6875f, 0.75f, 0.8125f, 0.875f, 1.0f };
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
constexpr int stateByteLimit = 64 * 1024;

struct AssetKey { Slot slot; const char* attribute; int firstVersion = 1; };
constexpr std::array assetKeys { AssetKey { Slot::cabinet, "cabinet" }, AssetKey { Slot::amp, "model" },
                                 AssetKey { Slot::cabinet2, "cabinet2", 5 }, AssetKey { Slot::amp2, "model2", 5 },
                                 AssetKey { Slot::convolutionReverb, "reverbIR", 31 },
                                 AssetKey { Slot::convolutionReverb2, "reverbIR2", 31 } };

constexpr const char* cabinetModelAttribute(Slot slot) noexcept
{
    return slot == Slot::cabinet2 ? "cabinetModel2" : "cabinetModel";
}

std::size_t assetGroup(Slot slot) noexcept
{
    switch (effectOf(slot))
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

juce::String factoryAssetTitle(Slot slot, CabinetModel model = CabinetModel::foundry)
{
    switch (effectOf(slot))
    {
        case Effect::cabinet: return juce::String::fromUTF8(cabinetModels[index(model)].name)
                                  + juce::String::fromUTF8(" · Modeled IR");
        case Effect::convolutionReverb: return "Factory Chamber IR";
        default: return "Circuit model";
    }
}

juce::String preparingAssetTitle(Slot slot)
{
    switch (effectOf(slot))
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

std::filesystem::path localPath(const juce::File& file)
{
   #if JUCE_WINDOWS
    return std::filesystem::path(file.getFullPathName().toWideCharPointer());
   #else
    return std::filesystem::path(file.getFullPathName().toStdString());
   #endif
}

Wave readReverbImpulse(const juce::File& file, double rate)
{
    if (file == juce::File())
        return {};
    constexpr auto maximumFrames = ConvolutionReverb::maximumSeconds * 192000;
    const auto source = readWave(localPath(file), maximumFrames, 4 * 1024 * 1024);
    if (source.left.size() > ConvolutionReverb::maximumSeconds * source.rate)
        throw std::runtime_error("Reverb IR exceeds the two-second limit");
    return prepareStereoImpulse(source, rate, static_cast<std::size_t>(std::ceil(rate * ConvolutionReverb::maximumSeconds)));
}

struct PreparedAsset
{
    std::unique_ptr<Cabinet> cabinet;
    std::unique_ptr<NamModel> model;
    std::unique_ptr<ConvolutionReverb> reverb;
    juce::String title;

    void storeIn(Engine::RigAssets& rig, Slot slot)
    {
        const auto bank = bankOf(slot);
        if (cabinet != nullptr)
            rig.cabinets[bank] = std::move(cabinet);
        else if (reverb != nullptr)
            rig.reverbs[bank] = std::move(reverb);
        else
            rig.models[bank] = std::move(model);
    }

    void publish(Engine& engine, Slot slot)
    {
        if (cabinet != nullptr)
            engine.publishCabinet(std::move(cabinet), slot);
        else if (reverb != nullptr)
            engine.publishReverb(std::move(reverb), slot);
        else
            engine.publishModel(std::move(model), slot);
    }
};

PreparedAsset prepareAsset(Slot slot, const juce::File& source, double rate, CabinetModel model)
{
    PreparedAsset result;
    result.title = source == juce::File() ? factoryAssetTitle(slot, model) : source.getFileName();
    if (effectOf(slot) == Effect::cabinet)
    {
        const auto impulse = source == juce::File() ? std::vector<float> {}
            : prepareImpulse(readWave(localPath(source), 32768, 1024 * 1024), rate);
        result.cabinet = Engine::prepareCabinet(rate, impulse, model);
        if (source != juce::File())
            result.title = juce::String::fromUTF8("Custom IR · ") + result.title;
    }
    else if (effectOf(slot) == Effect::convolutionReverb)
        result.reverb = Engine::prepareReverb(rate, readReverbImpulse(source, rate));
    else
    {
        result.model = NamModel::load(source == juce::File() ? std::filesystem::path() : localPath(source), rate);
        if (!result.model->displayName().empty())
            result.title = juce::String(result.model->displayName());
    }
    return result;
}

template<typename Visit>
void forEachEffectParameter(Effect effect, Visit visit)
{
    visit(effectSwitches[static_cast<std::size_t>(effect)]);
    for (const auto param : effectPresetParameters(effect))
        visit(param);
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

struct StateLayout
{
    std::size_t slots, parameterLimit;
};

StateLayout layoutForVersion(int version) noexcept
{
    const auto ampRevision = version - firstAmpControlVersion;
    if (ampRevision >= 0 && static_cast<std::size_t>(ampRevision) < ampControlIntroductions.size())
        return { slotCount, index(ampControlIntroductions[static_cast<std::size_t>(ampRevision)]) };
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
        case 40: return { slotCount, index(Param::ampModel) };
        default: return { slotCount, parameterCount };
    }
}

std::optional<RackChain> readRouting(const juce::XmlElement& document, int version)
{
    auto members = legacyEffectMask;
    const auto encodedSlots = layoutForVersion(version).slots;
    if (version >= 2)
    {
        const auto encodedMask = document.getStringAttribute("modules").toStdString();
        if (version < multiwordRackVersion && encodedMask.find(':') != std::string::npos)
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
        const auto width = version == 4 ? 4u : version <= 12 ? 5u : version <= 28 ? 6u : ParallelSection::fieldBits;
        const auto digits = version <= 28 ? 6 : 7;
        if (shape.isEmpty() || shape.length() > digits || !shape.containsOnly("0123456789")
            || shape.getIntValue() >= (1 << (3u * width)))
            return std::nullopt;
        parallel = ParallelSection::decode(static_cast<std::size_t>(shape.getIntValue()), width);
    }
    const RackChain chain { order, members, parallel };
    return chain.valid() ? std::optional { chain } : std::nullopt;
}
} // namespace

Processor::Processor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::mono(), true)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      state(*this, nullptr, "CyfrinAutomation", createParameters())
{
    for (std::size_t i = 0; i < parameters.size(); ++i)
        rawParameters[i] = state.getRawParameterValue(parameters[i].id);
    forEachDuplicateParameter([this](Effect effect, Param param)
    {
        duplicateParameters[index(param)] = state.getRawParameterValue(parameterId(duplicateSlot(effect), param));
    });
    for (const auto& asset : assetKeys)
        assetFor(asset.slot).message = factoryAssetTitle(asset.slot);
    setLatencySamples(static_cast<int>(Engine::latency));
}

Processor::~Processor()
{
    assetWorker.removeAllJobs(true, -1);
    cancelPendingUpdate();
}

juce::AudioProcessorValueTreeState::ParameterLayout Processor::createParameters()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const auto add = [&layout](Param param, const juce::ParameterID& id, const juce::String& name)
    {
        const auto& info = parameters[index(param)];
        if (info.toggle)
            layout.add(std::make_unique<juce::AudioParameterBool>(id, name, info.initial > 0.5f));
        else if (isDelayDivision(param))
        {
            juce::StringArray choices;
            for (const auto& division : delayDivisions)
                choices.add(division.name);
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, name, choices, static_cast<int>(info.initial)));
        }
        else if (param == Param::vibeMode)
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, name,
                juce::StringArray { "Chorus", "Vibrato" }, static_cast<int>(info.initial)));
        else if (param == Param::pingPongStart)
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, name,
                juce::StringArray { "Left", "Right" }, static_cast<int>(info.initial)));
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
        else
        {
            juce::NormalisableRange<float> range { info.minimum, info.maximum, info.step };
            if (juce::String(info.unit) == "Hz")
                range.setSkewForCentre(std::sqrt(info.minimum * info.maximum));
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
        if (effect < Effect::chorus && !supportsAsset(effect))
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
        forEachEffectParameter(effect, [&](Param param)
        {
            const auto& info = parameters[index(param)];
            add(param, juce::ParameterID(info.id, version), prefix + (param == effectSwitches[position] ? "Enabled" : info.name));
        });
        forEachEffectParameter(effect, [&](Param param) { addCopy(effect, param, version); });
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
        const auto& info = parameters[index(control)];
        const auto nextRelease = std::upper_bound(ampControlIntroductions.begin(), ampControlIntroductions.end(), control);
        const auto introduced = firstAmpControlVersion - 1 + static_cast<int>(nextRelease - ampControlIntroductions.begin());
        add(control, juce::ParameterID(info.id, introduced), "Amplifier " + juce::String(info.name));
        addCopy(Effect::amp, control, introduced);
    }
    return layout;
}

juce::String Processor::parameterId(Slot slot, Param parameter)
{
    return parameterKey(parameter, isDuplicate(slot));
}

void Processor::prepareToPlay(double sampleRate, int)
{
    const std::scoped_lock lock(assets);
    rate = sampleRate;
    midiBypass = false;
    Engine::RigAssets prepared;
    for (const auto& key : assetKeys)
    {
        auto& asset = assetFor(key.slot);
        asset.active = false;
        asset.message = factoryAssetTitle(key.slot, asset.cabinet);
        if (asset.file == juce::File() && asset.cabinet == CabinetModel::foundry)
            continue;
        try
        {
            auto loaded = prepareAsset(key.slot, asset.file, sampleRate, asset.cabinet);
            loaded.storeIn(prepared, key.slot);
            asset.active = asset.file != juce::File();
            asset.message = std::move(loaded.title);
        }
        catch (const std::exception& error)
        {
            asset.message += juce::String::fromUTF8(" · ") + juce::String(error.what());
        }
    }
    engine.prepareRig(sampleRate, std::move(prepared));
    displayedRate.store(static_cast<float>(sampleRate), std::memory_order_relaxed);
}

void Processor::releaseResources()
{
    const std::scoped_lock lock(assets);
    rate = 0;
}

bool Processor::isBusesLayoutSupported(const BusesLayout& layout) const
{
    const auto input = layout.getMainInputChannelSet();
    const auto output = layout.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono();
    const auto stereo = juce::AudioChannelSet::stereo();
    return (input == mono && (output == mono || output == stereo)) || (input == stereo && output == stereo);
}

void Processor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) { process(buffer, midi, false); }
void Processor::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) { process(buffer, midi, true); }

void Processor::process(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, bool bypassed)
{
    juce::ScopedNoDenormals noDenormals;
    for (const auto event : midi)
    {
        const auto* data = event.data;
        if (event.numBytes == 3 && (data[0] & 0xf0) == 0xb0 && data[1] == 102)
            midiBypass = data[2] >= 64;
    }
    midi.clear();
    if (buffer.getNumChannels() < 1 || buffer.getNumSamples() < 1)
        return;

    auto bpm = static_cast<double>(localTempo.load(std::memory_order_relaxed));
    if (wrapperType != wrapperType_Standalone)
        if (auto* playhead = getPlayHead())
            if (const auto position = playhead->getPosition())
                if (const auto hostTempo = position->getBpm(); hostTempo && std::isfinite(*hostTempo))
                    bpm = *hostTempo;
    effectiveTempo.store(static_cast<float>(std::clamp(bpm, 30.0, 320.0)), std::memory_order_relaxed);

    const auto stereo = buffer.getNumChannels() > 1;
    if (stereo && getTotalNumInputChannels() == 1)
        buffer.copyFrom(1, 0, buffer, 0, 0, buffer.getNumSamples());
    const auto playback = routing.audioPlayback();
    engine.processRack(buffer.getWritePointer(0), stereo ? buffer.getWritePointer(1) : nullptr,
                       static_cast<std::size_t>(buffer.getNumSamples()), values(), duplicateValues(),
                       playback, bpm, bypassed || midiBypass);
}

juce::AudioProcessorParameter* Processor::getBypassParameter() const
{
    return state.getParameter(parameters[index(Param::bypass)].id);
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

void Processor::resetRouting()
{
    const auto changed = routing.state().chain != RackChain{};
    routing.restore({});
    setDuplicateValues(defaults());
    if (changed)
        updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
}

void Processor::moveEffect(Slot source, Slot target)
{
    if (routing.move(source, target))
        updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
}

void Processor::moveEffectToSection(Slot slot, ChainSection section)
{
    if (routing.moveToSection(slot, section))
        updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
}

void Processor::splitRoutingBefore(Slot slot)
{
    if (routing.splitBefore(slot))
        updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
}

void Processor::joinRouting()
{
    if (routing.makeSerial())
        updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
}

bool Processor::insertEffect(Slot effect, Slot anchor, SignalRouting::Placement placement)
{
    if (!routing.insert(effect, anchor, placement))
        return false;
    setEffectEnabled(effect, true);
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
    return true;
}

bool Processor::replaceEffect(Slot source, Slot target)
{
    if (!routing.replace(source, target))
        return false;
    setEffectEnabled(target, true);
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
    return true;
}

bool Processor::duplicateEffect(Slot source)
{
    const auto effect = effectOf(source);
    const auto destination = duplicateSlot(effect);
    const auto current = routing.state().chain;
    if (destination == Slot::count || !current.contains(source) || current.contains(destination))
        return false;
    const auto controls = values();
    for (const auto param : effectPresetParameters(effect))
        setParameterValue(param, controls[index(param)], true);
    const auto enabled = effectSwitches[static_cast<std::size_t>(effect)];
    setParameterValue(enabled, controls[index(enabled)], true);
    if (!routing.insert(destination, source))
        return false;
    if (supportsAsset(effect))
    {
        juce::File file;
        CabinetModel model;
        {
            const std::scoped_lock lock(assets);
            const auto& original = assetFor(source);
            file = original.file;
            model = original.cabinet;
        }
        loadAsset(destination, std::move(file), true, model);
    }
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
    return true;
}

void Processor::removeEffect(Slot effect)
{
    if (routing.remove(effect))
        updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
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
        updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
}

void Processor::redoRouting()
{
    if (routing.redo())
        updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
}
void Processor::setLocalTempo(double bpm) noexcept
{
    if (std::isfinite(bpm))
    {
        const auto tempo = static_cast<float>(std::clamp(bpm, 30.0, 320.0));
        localTempo.store(tempo, std::memory_order_relaxed);
        effectiveTempo.store(tempo, std::memory_order_relaxed);
    }
}
double Processor::displayTempo() const noexcept { return effectiveTempo.load(std::memory_order_relaxed); }

juce::String Processor::presetName() const
{
    const std::scoped_lock lock(assets);
    return name;
}
void Processor::setPresetName(juce::String preset)
{
    const std::scoped_lock lock(assets);
    name = preset.substring(0, 100);
}

void Processor::getStateInformation(juce::MemoryBlock& destination)
{
    juce::XmlElement root("CyfrinTone");
    root.setAttribute("version", stateVersion);
    const auto chain = routing.state().chain;
    root.setAttribute("rackOrder", juce::String(SignalRouting::encodeRack(chain.order)));
    root.setAttribute("modules", juce::String(SignalRouting::encodeMembership(chain.included)));
    root.setAttribute("parallel", static_cast<int>(chain.parallel.encode()));
    root.setAttribute("tempo", static_cast<double>(localTempo.load(std::memory_order_relaxed)));
    {
        const std::scoped_lock lock(assets);
        root.setAttribute("name", name);
        for (const auto& key : assetKeys)
        {
            const auto& asset = assetFor(key.slot);
            root.setAttribute(key.attribute, asset.file.getFullPathName());
            if (effectOf(key.slot) == Effect::cabinet && asset.cabinet != CabinetModel::foundry)
                root.setAttribute(cabinetModelAttribute(key.slot), cabinetModels[index(asset.cabinet)].id);
        }
    }
    const auto snapshot = values();
    for (std::size_t i = 0; i < snapshot.size(); ++i)
    {
        auto* child = root.createNewChildElement("Parameter");
        child->setAttribute("id", parameters[i].id);
        child->setAttribute("value", static_cast<double>(snapshot[i]));
    }
    const auto copies = duplicateValues();
    forEachDuplicateParameter([&root, &copies](Effect effect, Param id)
    {
        auto* child = root.createNewChildElement("Parameter");
        child->setAttribute("id", parameterId(duplicateSlot(effect), id));
        child->setAttribute("value", static_cast<double>(copies[index(id)]));
    });
    copyXmlToBinary(root, destination);
}

bool Processor::importState(const void* data, int bytes)
{
    if (data == nullptr || bytes < 8 || bytes > stateByteLimit)
        return false;
    const auto document = getXmlFromBinary(data, bytes);
    if (document == nullptr || !document->hasTagName("CyfrinTone"))
        return false;
    const auto version = document->getIntAttribute("version");
    if (version < 1 || version > stateVersion)
        return false;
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
        if (seen[bank][position] || position >= parameterLimit
            || (copy && (version < 3 || duplicateParameters[position] == nullptr)))
            return false;
        const auto numeric = child->getStringAttribute("value");
        if (numeric.isEmpty() || numeric.containsOnly("0123456789.+-eE") == false)
            return false;
        restored[bank][position] = static_cast<float>(numeric.getDoubleValue());
        seen[bank][position] = true;
    }
    std::array<juce::File, assetKeys.size()> assetFiles;
    std::array<CabinetModel, assetKeys.size()> assetCabinets {};
    for (std::size_t i = 0; i < assetKeys.size(); ++i)
    {
        const auto& key = assetKeys[i];
        const auto path = version < key.firstVersion ? juce::String {} : document->getStringAttribute(key.attribute);
        if (path.length() > 4096 || (path.isNotEmpty() && !juce::File::isAbsolutePath(path)))
            return false;
        if (path.isNotEmpty())
            assetFiles[i] = juce::File(path);
        if (version >= cabinetModelVersion && effectOf(key.slot) == Effect::cabinet
            && document->hasAttribute(cabinetModelAttribute(key.slot)))
        {
            const auto id = document->getStringAttribute(cabinetModelAttribute(key.slot));
            const auto model = cabinetModelForId(id.toRawUTF8());
            if (!model || path.isNotEmpty())
                return false;
            assetCabinets[i] = *model;
        }
    }
    setPresetName(document->getStringAttribute("name", "Custom Rig"));
    setValues(restored[0]);
    setDuplicateValues(restored[1]);
    setLocalTempo(document->getDoubleAttribute("tempo", 120));
    for (std::size_t i = 0; i < assetKeys.size(); ++i)
        loadAsset(assetKeys[i].slot, std::move(assetFiles[i]), true, assetCabinets[i]);
    routing.restore(*chain);
    return true;
}

void Processor::setStateInformation(const void* data, int bytes) { (void) importState(data, bytes); }

Processor::AssetState& Processor::assetFor(Slot slot) noexcept
{
    return slotAssets[assetGroup(slot)][bankOf(slot)];
}

const Processor::AssetState& Processor::assetFor(Slot slot) const noexcept
{
    return slotAssets[assetGroup(slot)][bankOf(slot)];
}

void Processor::requestAsset(Slot slot, juce::File chosen)
{
    if (supportsAsset(effectOf(slot)))
        loadAsset(slot, std::move(chosen), false);
}

void Processor::selectCabinetModel(Slot slot, CabinetModel model)
{
    if (effectOf(slot) == Effect::cabinet && index(model) < cabinetModels.size())
        loadAsset(slot, {}, false, model);
}

Processor::AssetStatus Processor::assetStatus(Slot slot) const
{
    const std::scoped_lock lock(assets);
    const auto& asset = assetFor(slot);
    return { asset.message, asset.active, asset.cabinet };
}

void Processor::loadAsset(Slot slot, juce::File file, bool restoring, CabinetModel cabinet)
{
    const auto factoryCabinet = effectOf(slot) == Effect::cabinet && file == juce::File();
    unsigned request;
    {
        const std::scoped_lock lock(assets);
        auto& asset = assetFor(slot);
        if (file == juce::File() && file == asset.file && cabinet == asset.cabinet && !asset.active && !asset.loading
            && asset.message == factoryAssetTitle(slot, cabinet))
            return;
        request = ++asset.request;
        if (restoring || factoryCabinet)
        {
            asset.file = file;
            asset.cabinet = cabinet;
        }
        if (factoryCabinet)
            asset.active = false;
        asset.loading = true;
        asset.message = preparingAssetTitle(slot);
    }
    assetWorker.addJob(std::function<void()>([this, slot, file = std::move(file), request, restoring, cabinet]
    {
        updateAsset(slot, file, request, restoring, cabinet);
    }));
}

void Processor::updateAsset(Slot slot, const juce::File& source, unsigned request, bool restoring, CabinetModel cabinet)
{
    auto& asset = assetFor(slot);
    const auto fallback = factoryAssetTitle(slot);
    try
    {
        for (;;)
        {
            double currentRate;
            {
                const std::scoped_lock lock(assets);
                if (request != asset.request)
                    return;
                currentRate = rate;
            }
            auto prepared = prepareAsset(slot, source, currentRate > 0 ? currentRate : 48000.0, cabinet);
            {
                const std::scoped_lock lock(assets);
                if (request != asset.request)
                    return;
                if (rate != currentRate)
                    continue;
                if (rate > 0)
                    prepared.publish(engine, slot);
                asset.file = source;
                asset.cabinet = cabinet;
                asset.active = source != juce::File();
                asset.loading = false;
                asset.message = std::move(prepared.title);
            }
            if (!restoring)
                triggerAsyncUpdate();
            return;
        }
    }
    catch (const std::exception& error)
    {
        const std::scoped_lock lock(assets);
        if (request != asset.request)
            return;
        asset.loading = false;
        const auto useFallback = restoring || (effectOf(slot) == Effect::cabinet && source == juce::File());
        if (useFallback)
        {
            asset.active = false;
            asset.cabinet = CabinetModel::foundry;
            if (rate > 0)
                prepareAsset(slot, {}, rate, CabinetModel::foundry).publish(engine, slot);
        }
        asset.message = (useFallback ? fallback + juce::String::fromUTF8(" · ")
                                   : juce::String::fromUTF8("Import failed · "))
                        + juce::String(error.what());
    }
}

void Processor::handleAsyncUpdate()
{
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
} // namespace cyfrin

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new cyfrin::Processor(); }
