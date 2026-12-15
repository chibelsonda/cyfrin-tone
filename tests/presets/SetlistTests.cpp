#include "apps/plugin/Processor.h"
#include "core/serialization/Wave.h"
#include "features/presets/SetlistLibrary.h"
#include "features/presets/UserPresets.h"

#include <chrono>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <thread>
#include <utility>

namespace
{
using namespace std::chrono_literals;

void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

cyfrin::SetlistLibrary::State read(const cyfrin::SetlistLibrary& library)
{
    cyfrin::SetlistLibrary::State state;
    expect(library.read(state).wasOk(), "Could not read Live setlist test data");
    return state;
}

/// Wait for a background preload or publication without sleeping for a fixed render time.
bool waitFor(const auto& ready)
{
    const auto deadline = std::chrono::steady_clock::now() + 5s;
    while (!ready() && std::chrono::steady_clock::now() < deadline)
        std::this_thread::sleep_for(2ms);
    return ready();
}

/// Verify that claims are one-shot, survive lookahead changes, and reject a changed file or incompatible render format.
void checkPreloadClaims(const juce::File& ir)
{
    using namespace cyfrin;
    LivePresetPreload preload;
    const LivePresetPreload::Request request { juce::String("first"), 48000 };
    const RigAssetSource source { Slot::cabinet, ir, {} };
    const auto resolve = [&](const LivePresetPreload::Request&)
    {
        return LivePresetPreload::Plan { CabinetConvolution::standard, { source } };
    };
    preload.request(request, resolve);
    expect(waitFor([&] { return preload.ready(request); }), "Could not preload the test cabinet");
    expect(!preload.claim(source, 44100, CabinetConvolution::standard)
               && !preload.claim(source, 48000, CabinetConvolution::extended),
           "Preload reused a cabinet with a different clock or partition mode");
    const auto claimed = preload.claim(source, 48000, CabinetConvolution::standard);
    expect(claimed != nullptr && !preload.claim(source, 48000, CabinetConvolution::standard),
           "A prepared asset could be claimed twice");
    const LivePresetPreload::Request next { juce::String("next"), 48000 };
    preload.request(next, resolve);
    expect(!preload.ready(request)
               && claimed->take(48000, CabinetConvolution::standard).has_value()
               && !claimed->take(48000, CabinetConvolution::standard)
               && waitFor([&] { return preload.ready(next); }),
           "Moving to the next cue discarded an asset already claimed by the recall worker");
    auto stale = preload.claim(source, 48000, CabinetConvolution::standard);
    expect(stale != nullptr && ir.replaceWithText("A different file")
               && !stale->take(48000, CabinetConvolution::standard),
           "The recall worker reused an asset after its source changed");
}

/// Validate the saved-preset lookahead through the standalone processor and compare its recall state with the usual loader.
void checkLivePresetPreloading(const juce::File& folder)
{
    using namespace cyfrin;
    const auto ir = folder.getChildFile("Live cabinet.wav");
   #if JUCE_WINDOWS
    const std::filesystem::path irPath(ir.getFullPathName().toWideCharPointer());
   #else
    const std::filesystem::path irPath(ir.getFullPathName().toStdString());
   #endif
    const auto writeImpulse = [&]
    {
        writeWave(irPath, { 48000, { 0.8f, 0.2f, -0.1f }, {} });
    };
    writeImpulse();
    checkPreloadClaims(ir);
    writeImpulse();

    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    auto processor = std::make_unique<Processor>();
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    processor->prepareToPlay(48000, 128);
    expect(processor->insertEffect(Slot::convolutionReverb), "Could not add the convolution reverb fixture slot");

    juce::MemoryBlock state;
    processor->getStateInformation(state);
    auto document = juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
    expect(document != nullptr, "Could not read the standalone fixture state");
    document->setAttribute("cabinet", ir.getFullPathName());
    document->setAttribute("reverbIR", ir.getFullPathName());
    document->setAttribute("name", "Stage IR");
    const auto withNam = NamModel::available();
    if (withNam)
    {
        const auto capture = folder.getChildFile("Live amp.nam");
        expect(capture.replaceWithText(R"({"version":"0.7.0","architecture":"LSTM","sample_rate":48000,
            "metadata":{"name":"Stage Amp","input_level_dbu":3.5},
            "config":{"input_size":1,"hidden_size":1,"num_layers":1},"weights":[0,0,0,0,2,0,0,0,2,-2,0,2,0,0,1,0]})"),
               "Could not write the Live NAM capture fixture");
        document->setAttribute("model", capture.getFullPathName());
    }
    juce::AudioProcessor::copyXmlToBinary(*document, state);
    const auto file = folder.getChildFile("Stage IR.ct");
    expect(writePresetFile(file, state.getData(), state.getSize()), "Could not save a preset with external assets");
    const auto original = processor->activePresetReference();
    processor->preloadLivePreset(file);
    const auto prepared = [&] { return processor->livePresetPreloaded(file); };
    expect(waitFor(prepared) && processor->activePresetReference() == original && !processor->assetStatus(Slot::cabinet).custom,
           "Lookahead did not complete or changed the playing rig");
    expect(processor->importPresetFile(file) && !prepared(), "Preset recall did not claim its prepared assets");
    expect(waitFor([&] { return !processor->assetStatus(Slot::cabinet).loading && !processor->assetStatus(Slot::amp).loading
                               && !processor->assetStatus(Slot::convolutionReverb).loading; })
               && processor->presetName() == "Stage IR" && processor->assetStatus(Slot::cabinet).custom
               && processor->assetStatus(Slot::convolutionReverb).custom
               && (!withNam || processor->assetStatus(Slot::amp).calibration.inputDbu == 3.5f),
           "Preloaded recalls did not restore the expected assets and calibration");

    processor->preloadLivePreset(file);
    expect(waitFor(prepared), "A repeated Live cue could not prepare fresh asset instances");
    processor->prepareToPlay(44100, 128);
    expect(!prepared(), "Changing the device sample rate kept an incompatible preset marked ready");
    processor->preloadLivePreset(file);
    expect(waitFor(prepared), "Could not prepare the repeated cue at the new sample rate");
    processor->preloadLivePreset({});
    expect(!prepared(), "Leaving Live kept the lookahead marked ready");
    processor->releaseResources();
}
} // namespace

/// Exercise setlist storage, rig references, and the standalone lookahead used for Next.
void runSetlistTests(const juce::File& folder)
{
    const auto index = folder.getChildFile("Live Setlists.xml");
    const cyfrin::SetlistLibrary library(index), otherEditor(index);
    expect(read(library).lists.empty() && !index.exists(), "Opening Live created an empty setlist file");
    expect(library.create(juce::String::fromUTF8(" Café & Friends ")).wasOk()
               && otherEditor.create(juce::String::fromUTF8("café & friends")).failed()
               && library.create("Second Set").wasOk(), "Creating setlists or rejecting duplicate names failed");

    auto state = read(library);
    expect(state.lists.size() == 2 && state.active() == &state.lists.back()
               && state.lists.front().name == juce::String::fromUTF8("Café & Friends"),
           "Setlist order, names or active selection did not persist");
    const auto initial = state.lists.front();
    const auto second = state.lists.back();
    expect(otherEditor.select(initial.id).wasOk() && read(library).activeId == initial.id,
           "A second Live editor could not switch the selected setlist");

    const auto catalog = cyfrin::studioPresets();
    const cyfrin::PresetReference lead { juce::String::fromUTF8(catalog[0].id) };
    const cyfrin::PresetReference clean { juce::String::fromUTF8(catalog[1].id) };
    auto processor = std::make_unique<cyfrin::Processor>();
    expect(processor->selectFactoryPreset(0) && processor->activePresetReference() == lead,
           "A selected factory preset lost its stable ID");
    juce::MemoryBlock rig;
    processor->getStateInformation(rig);
    const cyfrin::UserPresets userPresets(folder.getChildFile("Presets"));
    juce::File file;
    expect(userPresets.save("Stage Lead", rig, file).wasOk(), "Could not save a setlist rig fixture");
    const cyfrin::PresetReference saved { file };

    auto arranged = initial;
    const cyfrin::SetlistEntry verse { lead, "Satellite", "Verse" };
    const cyfrin::SetlistEntry solo { saved, "Satellite", "Solo" };
    const cyfrin::SetlistEntry outro { lead, "Satellite", "Outro" };
    arranged.entries = { verse, solo, { clean, {}, {} }, outro };
    expect(library.update(initial, arranged).wasOk(), "Could not arrange factory presets, a saved rig and a repeated preset");
    auto reordered = arranged;
    reordered.name = "Encore";
    std::swap(reordered.entries[1], reordered.entries[2]);
    reordered.entries.erase(reordered.entries.begin() + 1);
    expect(otherEditor.update(arranged, reordered).wasOk() && library.update(arranged, arranged).failed()
               && library.remove(arranged).failed() && read(library).activeId == initial.id,
           "A stale editor overwrote or deleted the newer setlist");
    state = read(cyfrin::SetlistLibrary(index));
    expect(state.active() != nullptr && *state.active() == reordered && reordered.entries == std::vector { verse, solo, outro }
               && state.lists.back() == second, "Reordered and repeated entries changed on disk or affected another setlist");
    expect(userPresets.rename(file, "Finale Lead").wasOk() && processor->importPresetFile(file)
               && processor->presetName() == "Finale Lead" && processor->activePresetReference() == saved,
           "Renaming a saved preset broke a setlist link");
    expect(processor->selectFactoryPreset(1) && processor->validatePresetFile(file)
               && !processor->importPresetFile(folder.getChildFile("Missing.cyfrin"))
               && processor->activePresetReference() == clean, "Validation or failed recall changed the active rig reference");
    processor->setStateInformation(rig.getData(), static_cast<int>(rig.getSize()));
    expect(!processor->activePresetReference(), "Host restoration reused a previous preset reference");

    auto oversized = reordered;
    oversized.entries.resize(cyfrin::SetlistLibrary::maximumEntries + 1, { clean, {}, {} });
    expect(library.update(reordered, oversized).failed() && read(library).lists.front() == reordered,
           "An oversized update modified the setlist");
    expect(library.remove(reordered).wasOk() && read(library).active() == nullptr
               && read(library).lists == std::vector { second } && file.existsAsFile(),
           "Deleting a selected setlist kept the selection or changed existing presets");
    constexpr auto corrupt = "<LiveSetlists version=\"2\"/>";
    expect(index.replaceWithText(corrupt) && library.read(state).failed()
               && library.create("Rehearsal").failed() && index.loadFileAsString() == corrupt,
           "An unsupported setlist index was accepted or overwritten");

    juce::XmlElement legacy("LiveSetlists");
    legacy.setAttribute("version", 1);
    legacy.setAttribute("active", initial.id);
    auto* oldList = legacy.createNewChildElement("Setlist");
    oldList->setAttribute("id", initial.id);
    oldList->setAttribute("name", initial.name);
    oldList->createNewChildElement("Factory")->setAttribute("id", std::get<juce::String>(lead));
    oldList->createNewChildElement("File")->setAttribute("path", file.getFullPathName());
    expect(legacy.writeTo(index), "Could not write the original setlist format");
    const auto oldState = read(library);
    const auto original = *oldState.active();
    const std::vector<cyfrin::SetlistEntry> unlabeled { { lead, {}, {} }, { saved, {}, {} } };
    expect(original.entries == unlabeled, "A setlist without cue labels changed its preset references or order");

    auto labeled = original;
    const auto song = juce::String::fromUTF8("Café & Friends");
    labeled.entries[0].song = "  " + song + "  ";
    labeled.entries[1].section = "  Lead break  ";
    expect(library.update(original, labeled).wasOk(), "Could not label an existing setlist");
    const auto labeledState = read(otherEditor);
    const auto savedLabels = *labeledState.active();
    expect(savedLabels.entries == std::vector<cyfrin::SetlistEntry> { { lead, song, {} }, { saved, {}, "Lead break" } },
           "Labels did not round-trip with their original preset references");
    auto invalidLabels = savedLabels;
    invalidLabels.entries[0].section = "First\nSecond";
    expect(library.update(savedLabels, invalidLabels).failed() && *read(otherEditor).active() == savedLabels,
           "Rejected cue text changed the saved setlist");
    auto cleared = savedLabels;
    cleared.entries = unlabeled;
    expect(library.update(savedLabels, cleared).wasOk() && *read(otherEditor).active() == cleared,
           "Clearing optional labels changed unrelated setlist data");
    checkLivePresetPreloading(folder);
}
