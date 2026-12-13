#include "apps/plugin/Processor.h"
#include "features/presets/SetlistLibrary.h"
#include "features/presets/UserPresets.h"

#include <memory>
#include <stdexcept>
#include <utility>

namespace
{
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
} // namespace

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
}
