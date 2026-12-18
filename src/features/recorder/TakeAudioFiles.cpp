#include "features/recorder/TakeAudioFiles.h"
#include "core/audio/Spillover.h"
#include "features/cabinets/CabinetGeometry.h"
#include "features/recorder/TakeLibrary.h"
#include "features/recorder/PortableRigAssets.h"

#include <array>
#include <cmath>

#include <filesystem>
#include <utility>

namespace cyfrin
{
bool TakeAssetEvent::sourceMatches() const
{
    if (source == juce::File {})
        return !packaged;
    return source.existsAsFile() && source.getSize() == sourceBytes
        && (packaged ? matchesPackagedRigAsset(source) : source.getLastModificationTime() == sourceModified);
}

juce::Result writeTakeAutomation(const juce::File& file, std::span<const TakeAutomationEvent> events,
                                std::span<const TakeRoutingEvent> routing, std::span<const TakeAssetEvent> assets, bool packaged)
{
    auto root = juce::DynamicObject::Ptr(new juce::DynamicObject);
    root->setProperty("version", packaged ? 2 : 1);
    juce::Array<juce::var> entries;
    entries.ensureStorageAllocated(static_cast<int>(events.size()));
    for (const auto& event : events)
        entries.add(juce::Array<juce::var> { event.frame, event.parameter, parameters[static_cast<std::size_t>(event.parameter)].id,
                                            static_cast<double>(event.value), event.duplicate });
    root->setProperty("events", entries);
    juce::Array<juce::var> routingEntries;
    routingEntries.ensureStorageAllocated(static_cast<int>(routing.size()));
    for (const auto& event : routing)
    {
        juce::Array<juce::var> entry { event.frame, static_cast<int>(slotCount),
            juce::String(SignalRouting::encodeRack(event.chain.order)), juce::String(SignalRouting::encodeMembership(event.chain.included)),
            static_cast<int>(event.chain.parallel.encode()), juce::String(SignalRouting::encodeMembership(event.removals)),
            event.tempo, event.bypass };
        // Retain the original eight fields when the event carries no additional recall or reset information.
        if (event.presetRecall || event.spilloverRemovals != 0 || event.repeatedRemovals != 0 || event.spilloverEq != 0)
        {
            entry.add(event.presetRecall);
            entry.add(juce::String(SignalRouting::encodeMembership(event.spilloverRemovals)));
            entry.add(juce::String(SignalRouting::encodeMembership(event.repeatedRemovals)));
            if (event.spilloverEq != 0)
                entry.add(juce::String(SignalRouting::encodeMembership(event.spilloverEq)));
        }
        if (event.chain.graph.active())
            entry.add(juce::String::fromUTF8(event.chain.graph.encode().c_str()));
        routingEntries.add(std::move(entry));
    }
    root->setProperty("routing", routingEntries);
    juce::Array<juce::var> assetEntries;
    for (const auto& event : assets)
    {
        const auto found = std::find(takeAssetSlots.begin(), takeAssetSlots.end(), event.slot);
        if (found == takeAssetSlots.end())
            return juce::Result::fail("Invalid rig automation asset slot.");
        juce::String source;
        if (event.source != juce::File {})
        {
            if (packaged)
            {
                source = "assets/" + event.source.getFileName();
                if (resolvePackagedRigAsset(file.getParentDirectory(), event.slot, source) != event.source)
                    return juce::Result::fail("Invalid portable automation asset.");
            }
            else
                source = event.source.getRelativePathFrom(file.getParentDirectory());
        }
        const auto blend = event.cabinet.blendMicrophone
            ? juce::String(cabinetMicrophones[index(*event.cabinet.blendMicrophone)].id) : juce::String {};
        juce::Array<juce::var> entry { event.frame, static_cast<int>(found - takeAssetSlots.begin()), source,
            event.sourceBytes, event.sourceModified.toMilliseconds(), cabinetModels[index(event.cabinet.model)].id,
            cabinetMicrophones[index(event.cabinet.microphone)].id, blend };
        const auto& cabinet = event.cabinet;
        if (cabinet.primaryAdjustment != CabinetMicAdjustment {} || cabinet.secondaryAdjustment != CabinetMicAdjustment {})
        {
            if (assetEffect(event.slot) != Effect::cabinet || event.source != juce::File()
                || !validCabinetMicAdjustment(cabinet.model, cabinet.microphone, cabinet.primaryAdjustment)
                || !validCabinetMicAdjustment(cabinet.model, cabinet.blendMicrophone.value_or(CabinetMicrophone::factory),
                                              cabinet.secondaryAdjustment))
                return juce::Result::fail("Invalid recorded cabinet microphone placement.");
            entry.add(juce::String(encodeCabinetMicAdjustment(cabinet.primaryAdjustment)));
            entry.add(juce::String(encodeCabinetMicAdjustment(cabinet.secondaryAdjustment)));
        }
        else if (event.a2Size == NamA2Size::nano)
            entry.add("nano");
        assetEntries.add(std::move(entry));
    }
    root->setProperty("assets", assetEntries);
    return file.replaceWithText(juce::JSON::toString(juce::var(root.get()), true)) ? juce::Result::ok()
        : juce::Result::fail("Could not save Rig Automation.json.");
}

juce::Result readTakeAutomation(const juce::File& file, std::int64_t frames, std::vector<TakeAutomationEvent>& events,
                                std::vector<TakeRoutingEvent>* routing, std::vector<TakeAssetEvent>* assets)
{
    const auto invalid = juce::Result::fail("Could not read the take's rig automation.");
    if (file.getSize() <= 0 || file.getSize() > 8 * 1024 * 1024)
        return invalid;
    juce::var data;
    if (juce::JSON::parse(file.loadFileAsString(), data).failed())
        return invalid;
    const auto* root = data.getDynamicObject();
    if (root == nullptr || !root->getProperty("version").isInt())
        return invalid;
    const auto version = static_cast<int>(root->getProperty("version"));
    if (version != 1 && version != 2)
        return invalid;
    const auto* entries = root->getProperty("events").getArray();
    if (entries == nullptr || static_cast<std::size_t>(entries->size()) > maximumTakeAutomationEvents)
        return invalid;
    std::vector<TakeAutomationEvent> loaded;
    loaded.reserve(static_cast<std::size_t>(entries->size()));
    int previousFrame = -1;
    for (const auto& entry : *entries)
    {
        const auto* fields = entry.getArray();
        if (fields == nullptr || fields->size() != 5 || !(*fields)[0].isInt() || !(*fields)[1].isInt()
            || !(*fields)[2].isString() || !(*fields)[4].isBool())
            return invalid;
        const auto frame = static_cast<int>((*fields)[0]);
        if (frame < 0 || frame >= frames || frame < previousFrame)
            return invalid;
        previousFrame = frame;
        const auto id = (*fields)[2].toString();
        auto index = static_cast<int>((*fields)[1]);
        if (index < 0 || static_cast<std::size_t>(index) >= parameters.size() || id != parameters[static_cast<std::size_t>(index)].id)
        {
            const auto found = std::find_if(parameters.begin(), parameters.end(), [&](const auto& param) { return id == param.id; });
            if (found == parameters.end())
                continue;
            index = static_cast<int>(found - parameters.begin());
        }
        const auto& value = (*fields)[3];
        const auto number = static_cast<double>(value);
        const auto& param = parameters[static_cast<std::size_t>(index)];
        if ((!value.isDouble() && !value.isInt() && !value.isInt64()) || !std::isfinite(number))
            return invalid;
        loaded.push_back({ frame, index, std::clamp(static_cast<float>(number), param.minimum, param.maximum),
                           static_cast<bool>((*fields)[4]) });
    }
    std::vector<TakeRoutingEvent> loadedRouting;
    const auto& field = root->getProperty("routing");
    if (routing != nullptr && !field.isVoid())
    {
        const auto* changes = field.getArray();
        if (changes == nullptr || static_cast<std::size_t>(changes->size()) > maximumTakeRoutingEvents)
            return invalid;
        int lastFrame = -1;
        for (const auto& change : *changes)
        {
            auto* items = change.getArray();
            std::optional<PathGraph> graph;
            if (items && (items->size() == 9 || items->size() == 12 || items->size() == 13)
                && items->getLast().isString() && items->getLast().toString().containsChar(' '))
            {
                graph = PathGraph::decode(items->getLast().toString().toStdString());
                if (!graph)
                    return invalid;
                items->removeLast();
            }
            if (items == nullptr || (items->size() != 8 && items->size() != 11 && items->size() != 12))
                return invalid;
            const auto& values = *items;
            if (!values[0].isInt() || !values[1].isInt() || !values[2].isString() || !values[3].isString()
                || !values[4].isInt() || !values[5].isString() || (!values[6].isDouble() && !values[6].isInt()) || !values[7].isBool())
                return invalid;
            const auto frame = static_cast<int>(values[0]), slots = static_cast<int>(values[1]);
            const auto split = static_cast<int>(values[4]);
            const auto tempo = static_cast<double>(values[6]);
            if (frame <= lastFrame || frame < 0 || frame >= frames || slots <= 0 || slots > static_cast<int>(slotCount)
                || split < 0 || split >= (1 << (3 * ParallelSection::fieldBits)) || !std::isfinite(tempo)
                || tempo < minimumTempo || tempo > maximumTempo)
                return invalid;
            const auto order = SignalRouting::decodeRack(values[2].toString().toStdString(), static_cast<std::size_t>(slots));
            const auto mask = slotMaskFor(static_cast<std::size_t>(slots));
            const auto included = SignalRouting::decodeMembership(values[3].toString().toStdString(), mask);
            const auto removals = SignalRouting::decodeMembership(values[5].toString().toStdString(), mask);
            if (!order || !included || !removals)
                return invalid;
            bool presetRecall = false;
            SlotMask spillover, repeated, equalizers;
            if (items->size() >= 11)
            {
                if (!values[8].isBool() || !values[9].isString() || !values[10].isString())
                    return invalid;
                const auto decoded = SignalRouting::decodeMembership(values[9].toString().toStdString(), mask);
                const auto decodedRepeated = SignalRouting::decodeMembership(values[10].toString().toStdString(), mask);
                if (!decoded || !decodedRepeated || (*decoded & *included) != 0 || (*decodedRepeated & ~*removals) != 0)
                    return invalid;
                presetRecall = static_cast<bool>(values[8]);
                spillover = *decoded;
                repeated = *decodedRepeated;
            }
            if (items->size() == 12)
            {
                if (!values[11].isString() || !presetRecall || spillover == 0)
                    return invalid;
                const auto allowed = *included & spilloverEqSlots;
                const auto decoded = SignalRouting::decodeMembership(values[11].toString().toStdString(), allowed);
                if (!decoded)
                    return invalid;
                equalizers = *decoded;
            }
            RackChain chain { *order, *included, ParallelSection::decode(static_cast<std::size_t>(split)) };
            if (graph)
                chain.graph = *graph;
            if (!chain.valid())
                return invalid;
            loadedRouting.push_back({ frame, chain, *removals, tempo, static_cast<bool>(values[7]), presetRecall,
                                      spillover, repeated, equalizers });
            lastFrame = frame;
        }
    }
    std::vector<TakeAssetEvent> loadedAssets;
    const auto& assetsField = root->getProperty("assets");
    if (assets != nullptr && !assetsField.isVoid())
    {
        const auto* changes = assetsField.getArray();
        if (changes == nullptr || static_cast<std::size_t>(changes->size()) > maximumTakeAssetEvents)
            return invalid;
        int lastFrame = -1;
        for (const auto& change : *changes)
        {
            const auto* items = change.getArray();
            if (items == nullptr || items->size() < 8 || items->size() > 10)
                return invalid;
            const auto& values = *items;
            const auto numeric = [](const juce::var& value) { return value.isInt() || value.isInt64(); };
            if (!values[0].isInt() || !values[1].isInt() || !values[2].isString() || !numeric(values[3])
                || !numeric(values[4]) || !values[5].isString() || !values[6].isString() || !values[7].isString())
                return invalid;
            const auto frame = static_cast<int>(values[0]), slot = static_cast<int>(values[1]);
            const auto model = cabinetModelForId(values[5].toString().toStdString());
            const auto mic = cabinetMicrophoneForId(values[6].toString().toStdString());
            const auto blendId = values[7].toString();
            const auto blend = cabinetMicrophoneForId(blendId.toStdString());
            const auto path = values[2].toString();
            const auto bytes = static_cast<juce::int64>(values[3]);
            if (frame < lastFrame || frame < 0 || frame >= frames || slot < 0 || static_cast<std::size_t>(slot) >= takeAssetSlots.size()
                || !model || !mic || (blendId.isNotEmpty() && !blend) || bytes < 0 || (path.isEmpty() && bytes != 0))
                return invalid;
            const auto target = takeAssetSlots[static_cast<std::size_t>(slot)];
            const auto hasSize = values.size() == 9;
            if (hasSize && (assetEffect(target) != Effect::amp || path.isEmpty() || !values[8].isString()
                            || values[8].toString() != "nano"))
                return invalid;
            CabinetVoicing cabinet { *model, *mic, blend };
            if (values.size() == 10)
            {
                if (assetEffect(target) != Effect::cabinet || path.isNotEmpty() || !values[8].isString() || !values[9].isString())
                    return invalid;
                const auto primary = decodeCabinetMicAdjustment(values[8].toString().toStdString(), *model, *mic);
                const auto secondary = decodeCabinetMicAdjustment(values[9].toString().toStdString(), *model,
                                                                  blend.value_or(CabinetMicrophone::factory));
                if (!primary || !secondary)
                    return invalid;
                cabinet.primaryAdjustment = *primary;
                cabinet.secondaryAdjustment = *secondary;
            }
            juce::File source;
            const auto packaged = version == 2 && path.isNotEmpty();
            if (packaged)
            {
                source = resolvePackagedRigAsset(file.getParentDirectory(), target, path);
                if (source == juce::File {})
                    return juce::Result::fail("A packaged automation asset is missing or invalid.");
            }
            else if (path.isNotEmpty())
                source = file.getParentDirectory().getChildFile(path);
            loadedAssets.push_back({ frame, target, source, cabinet, bytes,
                juce::Time(static_cast<juce::int64>(values[4])), hasSize ? NamA2Size::nano : NamA2Size::standard, packaged });
            lastFrame = frame;
        }
    }
    events = std::move(loaded);
    if (routing != nullptr)
        *routing = std::move(loadedRouting);
    if (assets != nullptr)
        *assets = std::move(loadedAssets);
    return juce::Result::ok();
}

namespace
{
juce::File editFile(const Recorder::Take& take) { return take.folder.getChildFile("Take Edit.json"); }
}

bool TakeEdit::valid(std::int64_t original) const noexcept
{
    const auto stop = endFrame(original);
    return start >= 0 && stop > start && stop <= original && fadeIn >= 0 && fadeOut >= 0
        && fadeIn <= stop - start && fadeOut <= stop - start - fadeIn
        && std::isfinite(gainDb) && gainDb >= -60.0f && gainDb <= 12.0f
        && videoOffsetMs >= -1000 && videoOffsetMs <= 1000
        && std::all_of(trackGains.begin(), trackGains.end(), [](float db) { return std::isfinite(db) && db >= -60.0f && db <= 12.0f; });
}

TakeEdit TakeEdit::forTrack(TakeTrack track) const noexcept
{
    auto selection = *this;
    selection.gainDb = std::clamp(gainDb + trackGains[static_cast<std::size_t>(track)], -60.0f, 12.0f);
    selection.trackGains.fill(0.0f);
    return selection;
}

float TakeEdit::fadeGain(std::int64_t relativeFrame, std::int64_t length) const noexcept
{
    const auto in = fadeIn != 0 ? std::min(1.0f, static_cast<float>(relativeFrame) / fadeIn) : 1.0f;
    const auto out = fadeOut != 0 ? std::min(1.0f, static_cast<float>(length - 1 - relativeFrame) / fadeOut) : 1.0f;
    return in * out;
}

namespace
{
class EditedTakeReader final : public juce::AudioFormatReader
{
public:
    EditedTakeReader(std::unique_ptr<AudioFormatReader> original, TakeEdit settings, std::int64_t frames, int advance)
        : AudioFormatReader(nullptr, original->getFormatName()), source(std::move(original)), edit(settings),
          gain(juce::Decibels::decibelsToGain(edit.gainDb, -100.0f)), sourceAdvance(advance), originalFrames(frames)
    {
        sampleRate = source->sampleRate;
        numChannels = source->numChannels;
        lengthInSamples = edit.endFrame(frames) - edit.start;
        usesFloatingPointData = true;
        bitsPerSample = 32;
    }

    bool readSamples(int* const* dest, int channels, int offset, juce::int64 position, int count) override
    {
        const auto available = std::min<juce::int64>(lengthInSamples, std::max<std::int64_t>(0, originalFrames - sourceAdvance - edit.start));
        clearSamplesBeyondAvailableLength(dest, channels, offset, position, count, available);
        if (count <= 0)
            return true;
        std::array<float*, 2> audio {};
        for (int ch = 0; ch < channels; ++ch)
            if (dest[ch] != nullptr)
                audio[static_cast<std::size_t>(ch)] = reinterpret_cast<float*>(dest[ch] + offset);
        if (!source->read(audio.data(), channels, position + edit.start + sourceAdvance, count))
            return false;
        for (int frame = 0; frame < count; ++frame)
        {
            const auto level = gain * edit.fadeGain(position + frame, lengthInSamples);
            for (auto* channel : audio)
                if (channel != nullptr)
                    channel[frame] *= level;
        }
        return true;
    }

private:
    std::unique_ptr<AudioFormatReader> source;
    TakeEdit edit;
    float gain;
    int sourceAdvance;
    std::int64_t originalFrames;
};
}

std::unique_ptr<juce::AudioFormatReader> openEditedTakeReader(std::unique_ptr<juce::AudioFormatReader> source,
                                                           const TakeEdit& edit, std::int64_t originalFrames, int sourceAdvance)
{
    if (edit.start == 0 && edit.end == 0 && edit.fadeIn == 0 && edit.fadeOut == 0 && edit.gainDb == 0.0f && sourceAdvance == 0)
        return source;
    if (!source || source->numChannels < 1 || source->numChannels > 2 || sourceAdvance < 0 || sourceAdvance >= originalFrames
        || originalFrames > source->lengthInSamples || !edit.valid(originalFrames))
        return {};
    return std::make_unique<EditedTakeReader>(std::move(source), edit, originalFrames, sourceAdvance);
}

juce::Result loadTakeEdit(const Recorder::Take& take, TakeEdit& edit)
{
    const auto file = editFile(take);
    if (!file.exists())
    {
        edit = {};
        return juce::Result::ok();
    }
    const auto error = juce::Result::fail("Could not read Take Edit.json.");
    juce::var root;
    if (file.getSize() <= 0 || file.getSize() > 4096 || juce::JSON::parse(file.loadFileAsString(), root).failed())
        return error;
    const auto* data = root.getDynamicObject();
    if (data == nullptr || !data->getProperty("version").isInt() || static_cast<int>(data->getProperty("version")) != 1)
        return error;
    const auto field = [&](const char* name) { return data->getProperty(name); };
    const auto readFrame = [&](const char* name) -> juce::int64
    {
        const auto value = field(name);
        return value.isInt() || value.isInt64() ? static_cast<juce::int64>(value) : -1;
    };
    const auto gain = field("gainDb");
    const auto offset = field("videoOffsetMs");
    if (!gain.isInt() && !gain.isInt64() && !gain.isDouble())
        return error;
    if (!offset.isVoid() && !offset.isInt())
        return error;
    TakeEdit loaded { readFrame("start"), readFrame("end"), readFrame("fadeIn"), readFrame("fadeOut"),
                      static_cast<float>(static_cast<double>(gain)), static_cast<int>(offset) };
    const auto gains = field("trackGains");
    if (!gains.isVoid())
    {
        const auto* values = gains.getArray();
        if (values == nullptr || values->size() < 5 || values->size() > static_cast<int>(loaded.trackGains.size()))
            return error;
        for (int index = 0; index < values->size(); ++index)
        {
            const auto& value = values->getReference(index);
            if (!value.isInt() && !value.isInt64() && !value.isDouble())
                return error;
            loaded.trackGains[static_cast<std::size_t>(index)] = static_cast<float>(static_cast<double>(value));
        }
    }
    if (!loaded.valid(take.frames))
        return error;
    edit = loaded;
    return juce::Result::ok();
}

juce::Result saveTakeEdit(const Recorder::Take& take, const TakeEdit& edit)
{
    if (!edit.valid(take.frames))
        return juce::Result::fail("Set a valid in and out point, fade lengths, and gain between -60 and +12 dB.");
    const auto object = juce::DynamicObject::Ptr(new juce::DynamicObject);
    object->setProperty("version", 1);
    object->setProperty("start", static_cast<juce::int64>(edit.start));
    object->setProperty("end", static_cast<juce::int64>(edit.end));
    object->setProperty("fadeIn", static_cast<juce::int64>(edit.fadeIn));
    object->setProperty("fadeOut", static_cast<juce::int64>(edit.fadeOut));
    object->setProperty("gainDb", static_cast<double>(edit.gainDb));
    object->setProperty("videoOffsetMs", edit.videoOffsetMs);
    juce::Array<juce::var> gains;
    for (const auto gain : edit.trackGains)
        gains.add(static_cast<double>(gain));
    object->setProperty("trackGains", gains);
    return editFile(take).replaceWithText(juce::JSON::toString(juce::var(object.get()), true))
        ? juce::Result::ok() : juce::Result::fail("Could not save Take Edit.json.");
}

/// Reopen a bounded WAV as a sequential stream and reject a format change between
/// validation and copy. The reader owns the stream for subsequent file identity checks.
static TakeStemInput reopenStem(const juce::MemoryMappedAudioFormatReader& verified)
{
    const auto& source = verified.getFile();
    const auto size = source.getSize();
    const auto modified = source.getLastModificationTime();
    auto stream = source.createInputStream();
    if (!stream)
        return {};

    auto* file = stream.get();
    std::unique_ptr<juce::AudioFormatReader> reader(juce::WavAudioFormat().createReaderFor(stream.release(), true));
    if (!reader || reader->lengthInSamples != verified.lengthInSamples || reader->sampleRate != verified.sampleRate
        || reader->numChannels != verified.numChannels || reader->bitsPerSample != verified.bitsPerSample)
        return {};
    return { std::move(reader), file, size, modified };
}

TakeStemInput openTakeInput(const Recorder::Take& take, const juce::File& source)
{
    const auto verified = openTakeStem(source);
    if (!verified || verified->lengthInSamples != take.frames || verified->sampleRate != take.sampleRate)
        return {};
    return reopenStem(*verified);
}

bool TakeStemInput::unchanged() const
{
    const auto& source = stream->getFile();
    return source.getSize() == size && source.getLastModificationTime() == modified;
}

TakeFileResult createTakeOutputFolder(const juce::File& destination, const juce::String& name)
{
    if (!destination.isDirectory())
        return { juce::Result::fail("Choose an existing destination folder."), {} };

    for (int index = 1; !audioFileJobCancelled(); ++index)
    {
        const auto candidate = destination.getChildFile(index == 1 ? name : name + " (" + juce::String(index) + ")");
        std::error_code error;
        const auto& path = candidate.getFullPathName();
       #if JUCE_WINDOWS
        const std::filesystem::path nativePath(path.toWideCharPointer());
       #else
        const std::filesystem::path nativePath(path.toStdString());
       #endif
        if (std::filesystem::create_directory(nativePath, error))
            return { juce::Result::ok(), candidate };
        if (error && error != std::errc::file_exists)
            return { juce::Result::fail("Could not create an output folder. " + juce::String(error.message())), {} };
    }
    return { juce::Result::fail("File operation canceled."), {} };
}

TakeFileResult recoverTakeAudio(const juce::File& sourceFolder, const juce::File& destination,
                                const ProjectRecoveryAudio* project)
{
    const auto arrangementInputs = project ? project->inputCount : 0;
    if (arrangementInputs < 0 || arrangementInputs >= maximumRecorderInputs)
        return { juce::Result::fail("The project input list is invalid."), {} };
    if (sourceFolder.getNumberOfChildFiles(juce::File::findFiles, "*.partial.wav") == 0)
        return { juce::Result::fail("This folder has no partial WAVs to recover."), {} };
    struct Stem { juce::String name; TakeStemInput input; };
    std::vector<Stem> stems;
    for (const auto* name : { "Dry DI", "Processed", "Second Processed", "Practice Mix", "Backing Track", "Microphone", "Input Gain DI" })
        stems.push_back({ name, {} });
    const Recorder::Take sourceTake { sourceFolder };
    for (unsigned port = 0; port < Recorder::routeStemCount; ++port)
        stems.push_back({ sourceTake.routeFile(port).getFileNameWithoutExtension(), {} });
    for (int i = 0; i < arrangementInputs; ++i)
        stems.push_back({ sourceTake.additionalInputFile(i).getFileNameWithoutExtension(), {} });
    juce::WavAudioFormat wav;
    // A corrupt first stem cannot establish a different clock for the rest of a project.
    double rate = project ? project->sampleRate : 0.0;
    juce::int64 frames = 0;
    bool omitted = false;
    for (auto& stem : stems)
    {
        if (project && !project->stems.contains(stem.name))
            continue;
        const auto file = sourceFolder.getChildFile(stem.name + ".wav");
        const auto valid = openRecoveryStem(file, rate);
        if (!valid)
        {
            omitted |= file.existsAsFile() || file.getSiblingFile(stem.name + ".partial.wav").existsAsFile();
            continue;
        }
        stem.input = reopenStem(*valid);
        if (!stem.input.reader)
            return { juce::Result::fail("Cannot reopen " + stem.name + ". Check the source before retrying recovery."), {} };
        rate = valid->sampleRate;
        frames = frames > 0 ? std::min(frames, valid->lengthInSamples) : valid->lengthInSamples;
    }
    // An arrangement can survive with only a microphone or the second processed rig.
    if (frames == 0 || (!project && !stems[0].input.reader && !stems[1].input.reader && !stems[6].input.reader))
        return { juce::Result::fail("No readable recording WAV checkpoint was found."), {} };
    auto created = createTakeOutputFolder(destination, "Recovered - " + sourceFolder.getFileName());
    if (created.status.failed())
        return created;
    const Recorder::Take recoveredTake { created.folder };
    const auto cleanup = juce::ScopeGuard { [&]
    {
        if (created.folder != juce::File {})
        {
            for (const auto& stem : stems)
                created.folder.getChildFile(stem.name + ".wav").deleteFile();
            created.folder.getChildFile("Take.json").deleteFile();
            recoveredTake.rigFileForSave().deleteFile();
            recoveredTake.secondRigSnapshot().deleteFile();
            recoveredTake.mixerFile().deleteFile();
            created.folder.deleteFile();
        }
    } };
    for (const auto& stem : stems)
    {
        if (!stem.input.reader)
            continue;
        const auto options = juce::AudioFormatWriterOptions{}.withSampleRate(rate)
            .withNumChannels(static_cast<int>(stem.input.reader->numChannels)).withBitsPerSample(static_cast<int>(stem.input.reader->bitsPerSample));
        const auto write = writeAudioFile(created.folder.getChildFile(stem.name + ".wav"), wav, options,
            [&](juce::AudioFormatWriter& writer)
            {
                constexpr juce::int64 block = 16384;
                for (juce::int64 first = 0; first < frames; first += block)
                {
                    if (audioFileJobCancelled())
                        return juce::Result::fail("Recovery canceled.");
                    if (!writer.writeFromAudioReader(*stem.input.reader, first, std::min(block, frames - first)))
                        return juce::Result::fail("Could not recover " + stem.name + ".wav.");
                }
                return juce::Result::ok();
            });
        if (write.failed())
            return { write, {} };
    }
    for (const auto& stem : stems)
        if (stem.input.reader && !stem.input.unchanged())
            return { juce::Result::fail(stem.name + " changed during recovery. Stop recording and retry."), {} };
    if (static_cast<bool>(stems[0].input.reader) != static_cast<bool>(stems[1].input.reader)
        && !created.folder.getChildFile("Take.json").replaceWithText(stems[0].input.reader ? "{\"version\":1,\"guitar\":\"dry\"}"
                                                                                   : "{\"version\":1,\"guitar\":\"processed\"}"))
        return { juce::Result::fail("Could not save the recovered take's metadata."), {} };
    if (const auto rig = sourceTake.rigFile(); rig.existsAsFile() && !rig.copyFileTo(recoveredTake.rigFileForSave()))
        omitted = true;
    if (const auto rig = sourceTake.secondRigSnapshot(); rig.existsAsFile() && !rig.copyFileTo(recoveredTake.secondRigSnapshot()))
        omitted = true;
    if (const auto mixer = sourceTake.mixerFile(); mixer.existsAsFile() && !mixer.copyFileTo(recoveredTake.mixerFile()))
        omitted = true;
    return { juce::Result::ok(), std::exchange(created.folder, {}), omitted ? "Some source files could not be recovered." : "" };
}
} // namespace cyfrin
