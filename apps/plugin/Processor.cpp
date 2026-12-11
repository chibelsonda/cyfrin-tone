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
constexpr int stateVersion = 17;
constexpr int stateByteLimit = 64 * 1024;

struct AssetKey { Slot slot; const char* attribute; };
constexpr std::array assetKeys { AssetKey { Slot::cabinet, "cabinet" }, AssetKey { Slot::amp, "model" },
                                 AssetKey { Slot::cabinet2, "cabinet2" }, AssetKey { Slot::amp2, "model2" } };

bool supportsAsset(Effect effect) noexcept { return effect == Effect::amp || effect == Effect::cabinet; }

juce::String factoryAssetTitle(Slot slot)
{
    return juce::String::fromUTF8(effectOf(slot) == Effect::cabinet ? "Foundry 4×12 · Factory IR"
                                                                 : "Vesper 50 · Circuit model");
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

std::vector<float> readImpulse(const juce::File& file, double rate)
{
    if (file == juce::File())
        return {};
    return prepareImpulse(readWave(localPath(file), 32768, 1024 * 1024), rate);
}

struct PreparedAsset
{
    std::unique_ptr<Cabinet> cabinet;
    std::unique_ptr<NamModel> model;
    juce::String title;
};

PreparedAsset prepareAsset(Slot slot, const juce::File& source, double rate)
{
    PreparedAsset result;
    result.title = source == juce::File() ? factoryAssetTitle(slot) : source.getFileName();
    if (effectOf(slot) == Effect::cabinet)
        result.cabinet = Engine::prepareCabinet(rate, readImpulse(source, rate));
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
        default: return { slotCount, parameterCount };
    }
}

std::optional<RackChain> readRouting(const juce::XmlElement& document, int version)
{
    auto members = legacyEffectMask;
    const auto encodedSlots = layoutForVersion(version).slots;
    if (version >= 2)
    {
        const auto parsed = SignalRouting::decodeMembership(document.getStringAttribute("modules").toStdString(),
                                                             slotMaskFor(encodedSlots));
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
        const auto decoded = SignalRouting::decodeRack(encoded.toStdString(), encodedSlots);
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
        const auto width = version == 4 ? 4u : version <= 12 ? 5u : ParallelSection::fieldBits;
        if (shape.isEmpty() || shape.length() > 6 || !shape.containsOnly("0123456789")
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
        if (supportsAsset(effect))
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
        asset.message = factoryAssetTitle(key.slot);
        if (asset.file == juce::File())
            continue;
        try
        {
            auto loaded = prepareAsset(key.slot, asset.file, sampleRate);
            const auto bank = bankOf(key.slot);
            if (loaded.cabinet != nullptr)
                prepared.cabinets[bank] = std::move(loaded.cabinet);
            else
                prepared.models[bank] = std::move(loaded.model);
            asset.active = true;
            asset.message = std::move(loaded.title);
        }
        catch (const std::exception& error)
        {
            asset.message += juce::String::fromUTF8(" · ") + juce::String(error.what());
        }
    }
    engine.prepareRig(sampleRate, std::move(prepared));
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
    const auto chain = routing.audioChain();
    engine.processRack(buffer.getWritePointer(0), stereo ? buffer.getWritePointer(1) : nullptr,
                       static_cast<std::size_t>(buffer.getNumSamples()), chain.renderValues(values()),
                       chain.renderValues(duplicateValues(), true), chain.order, bpm, bypassed || midiBypass,
                       chain.renderSection());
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
    return result;
}

Values Processor::duplicateValues() const noexcept
{
    Values result {};
    for (std::size_t i = 0; i < result.size(); ++i)
        if (const auto* value = duplicateParameters[i])
            result[i] = value->load(std::memory_order_relaxed);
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
    const auto normalized = parameter.convertTo0to1(value);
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
        {
            const std::scoped_lock lock(assets);
            file = assetFor(source).file;
        }
        loadAsset(destination, std::move(file), true);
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

std::string Processor::exportEffectPreset(Slot slot) const
{
    if (!routing.state().chain.contains(slot))
        return {};
    const auto effect = effectOf(slot);
    const auto& live = isDuplicate(slot) ? duplicateParameters : rawParameters;
    EffectPreset preset { effect };
    const auto ids = effectPresetParameters(effect);
    for (std::size_t i = 0; i < ids.size(); ++i)
        preset.settings[i] = live[index(ids[i])]->load(std::memory_order_relaxed);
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
    root.setAttribute("modules", juce::String(static_cast<juce::uint64>(chain.included)));
    root.setAttribute("parallel", static_cast<int>(chain.parallel.encode()));
    root.setAttribute("tempo", static_cast<double>(localTempo.load(std::memory_order_relaxed)));
    {
        const std::scoped_lock lock(assets);
        root.setAttribute("name", name);
        for (const auto& key : assetKeys)
            root.setAttribute(key.attribute, assetFor(key.slot).file.getFullPathName());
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
    for (std::size_t i = 0; i < assetKeys.size(); ++i)
    {
        const auto& key = assetKeys[i];
        const auto path = version < 5 && isDuplicate(key.slot) ? juce::String {} : document->getStringAttribute(key.attribute);
        if (path.length() > 4096 || (path.isNotEmpty() && !juce::File::isAbsolutePath(path)))
            return false;
        if (path.isNotEmpty())
            assetFiles[i] = juce::File(path);
    }
    setPresetName(document->getStringAttribute("name", "Custom Rig"));
    setValues(restored[0]);
    setDuplicateValues(restored[1]);
    setLocalTempo(document->getDoubleAttribute("tempo", 120));
    for (std::size_t i = 0; i < assetKeys.size(); ++i)
        loadAsset(assetKeys[i].slot, std::move(assetFiles[i]), true);
    routing.restore(*chain);
    return true;
}

void Processor::setStateInformation(const void* data, int bytes) { (void) importState(data, bytes); }

Processor::AssetState& Processor::assetFor(Slot slot) noexcept
{
    return (effectOf(slot) == Effect::cabinet ? cabinetAssets : modelAssets)[bankOf(slot)];
}

const Processor::AssetState& Processor::assetFor(Slot slot) const noexcept
{
    return (effectOf(slot) == Effect::cabinet ? cabinetAssets : modelAssets)[bankOf(slot)];
}

void Processor::requestAsset(Slot slot, juce::File chosen)
{
    if (supportsAsset(effectOf(slot)))
        loadAsset(slot, std::move(chosen), false);
}

Processor::AssetStatus Processor::assetStatus(Slot slot) const
{
    const std::scoped_lock lock(assets);
    const auto& asset = assetFor(slot);
    return { asset.message, asset.active };
}

void Processor::loadAsset(Slot slot, juce::File file, bool restoring)
{
    unsigned request;
    {
        const std::scoped_lock lock(assets);
        auto& asset = assetFor(slot);
        if (file == juce::File() && file == asset.file && !asset.active && asset.request == 0)
            return;
        request = ++asset.request;
        if (restoring)
            asset.file = file;
        asset.message = juce::String::fromUTF8(effectOf(slot) == Effect::cabinet ? "Preparing cabinet IR…"
                                                                                : "Preparing neural capture…");
    }
    assetWorker.addJob(std::function<void()>([this, slot, file = std::move(file), request, restoring]
    {
        updateAsset(slot, file, request, restoring);
    }));
}

void Processor::updateAsset(Slot slot, const juce::File& source, unsigned request, bool restoring)
{
    const auto isCabinet = effectOf(slot) == Effect::cabinet;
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
            auto prepared = prepareAsset(slot, source, currentRate > 0 ? currentRate : 48000.0);
            {
                const std::scoped_lock lock(assets);
                if (request != asset.request)
                    return;
                if (rate != currentRate)
                    continue;
                if (rate > 0)
                {
                    if (isCabinet)
                        engine.publishCabinet(std::move(prepared.cabinet), slot);
                    else
                        engine.publishModel(std::move(prepared.model), slot);
                }
                asset.file = source;
                asset.active = source != juce::File();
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
        if (restoring)
        {
            asset.active = false;
            if (rate > 0)
            {
                if (isCabinet)
                    engine.publishCabinet(Engine::prepareCabinet(rate), slot);
                else
                    engine.publishModel(std::make_unique<NamModel>(), slot);
            }
        }
        asset.message = (restoring ? fallback + juce::String::fromUTF8(" · ")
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
