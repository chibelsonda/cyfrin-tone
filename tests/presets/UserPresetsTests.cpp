#include "apps/plugin/Processor.h"
#include "features/midi/MidiPresetPrograms.h"
#include "features/presets/PresetFavorites.h"
#include "features/presets/PresetFiles.h"
#include "features/presets/UserPresets.h"

#include <memory>
#include <stdexcept>

namespace
{
void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

juce::MemoryBlock readFile(const juce::File& file)
{
    juce::MemoryBlock data;
    expect(file.loadFileAsData(data), "Could not read saved preset fixture");
    return data;
}

juce::String presetId(const juce::MemoryBlock& data)
{
    const auto xml = juce::AudioProcessor::getXmlFromBinary(data.getData(), static_cast<int>(data.getSize()));
    expect(xml && xml->hasTagName("CyfrinTone"), "Saved user preset is not a rig file");
    return xml->getStringAttribute("presetId");
}

std::vector<juce::File> listedFiles(const cyfrin::UserPresets& library)
{
    std::vector<cyfrin::UserPresets::Entry> entries;
    expect(library.list(entries).wasOk(), "Could not read the user preset list");
    std::vector<juce::File> files;
    for (const auto& entry : entries)
        files.push_back(entry.file);
    return files;
}
} // namespace

void runUserPresetsTests(const juce::File& folder)
{
    const auto directory = folder.getChildFile("Presets");
    const cyfrin::UserPresets library(directory), otherEditor(directory);
    expect(listedFiles(library).empty() && !directory.exists(), "Browsing an empty library wrote files");

    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    auto processor = std::make_unique<cyfrin::Processor>();
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    expect(processor->selectFactoryPreset(0) && processor->insertEffect(cyfrin::Slot::stereoBalance),
           "Could not prepare user preset rig");
    const auto originalName = processor->presetName();
    const auto originalChain = processor->routingState().chain;
    juce::MemoryBlock rig;
    processor->getStateInformation(rig);
    const auto title = juce::String::fromUTF8("Café & Lead");
    juce::File first;
    expect(library.save(title, rig, first).wasOk() && first.getParentDirectory() == directory
           && first.getFileName() == title + ".ct" && processor->presetName() == originalName,
           "Saving a named rig failed, wrote outside the library, or changed the active rig name");

    const auto original = readFile(first);
    juce::File second;
    expect(otherEditor.save(title, rig, second).wasOk() && second.getFileName() == title + " (2).ct"
           && readFile(first) == original, "Saving a duplicate replaced the original file");
    const auto firstId = presetId(original);
    const auto secondId = presetId(readFile(second));
    expect(!juce::Uuid(firstId).isNull() && !juce::Uuid(secondId).isNull() && firstId != secondId,
           "Managed copies did not retain distinct UUIDs");
    expect(processor->selectFactoryPreset(1) && processor->importPresetFile(second)
           && processor->routingState().chain == originalChain && processor->presetName() == title + " (2)",
           "The saved rig lost routing or its library name during recall");

    const auto copied = directory.getChildFile("Existing import.cyfrin");
    const auto partial = directory.getChildFile("Incomplete.tmp");
    const auto effect = directory.getChildFile("Copy.cyfrinfx");
    expect(cyfrin::writePresetFile(copied, rig.getData(), rig.getSize()) && partial.replaceWithText("partial")
           && copied.copyFileTo(effect) && processor->validatePresetFile(copied) && !processor->validatePresetFile(effect),
           "A legacy rig or the exclusion of effect preset files failed");
    expect(listedFiles(library) == std::vector { first, second, copied },
           "The library did not list manually copied rigs or included non-rig files");

    juce::File failed;
    expect(library.save("../bad", rig, failed).failed() && library.save(" ", rig, failed).failed()
           && library.save("Broken", {}, failed).failed() && failed == juce::File {}
           && listedFiles(library) == std::vector { first, second, copied },
           "An invalid name or malformed snapshot created a file");

    const auto program = cyfrin::MidiPresetPrograms::firstUserProgram;
    const cyfrin::PresetFavorites favorites(folder.getChildFile("Favorites.xml"));
    expect(favorites.setFavorite(first, true).wasOk() && processor->assignMidiPreset(program, first),
           "Could not link the preset to favorites and a MIDI program");
    const auto savedAssignments = processor->standaloneMidiPresets()->saveAssignments();
    expect(library.rename(first, title + " (2)").failed() && readFile(first) == original,
           "Rename overwrote a preset or accepted a name collision");
    expect(library.rename(first, "Stage Lead").wasOk() && first.existsAsFile() && presetId(readFile(first)) == firstId,
           "Rename moved the preset or changed its UUID");
    expect(library.displayName(first) == "Stage Lead"
           && listedFiles(library) == std::vector { second, copied, first }, "The User list still showed the old name or order");
    std::vector<cyfrin::PresetReference> links;
    expect(favorites.read(links).wasOk() && links == std::vector<cyfrin::PresetReference> { first }
           && processor->standaloneMidiPresets()->restoreAssignments(*savedAssignments)
           && processor->recallMidiPreset(program) && processor->presetName() == "Stage Lead"
           && processor->routingState().chain == originalChain, "Rename broke a favorite or saved MIDI assignment");

    const auto renamed = readFile(first);
    juce::File duplicate;
    expect(library.duplicate(first, "Stage Lead", duplicate).wasOk() && duplicate != first
           && library.displayName(duplicate) == "Stage Lead (2)" && readFile(first) == renamed,
           "Duplicate replaced the source or missed a display name collision");
    expect(presetId(readFile(duplicate)) != firstId && processor->importPresetFile(duplicate)
           && processor->routingState().chain == originalChain, "Duplicate shared an ID or used the wrong rig");
    expect(library.rename(copied, "Legacy Rename").wasOk() && library.displayName(copied) == "Legacy Rename"
           && !juce::Uuid(presetId(readFile(copied))).isNull(), "A legacy rig could not be renamed in place");
    expect(library.classify(copied, "Lead", "Legacy").wasOk()
           && favorites.setFavorite(copied, true).wasOk() && processor->assignMidiPreset(program + 1, copied),
           "Legacy rigs could not be classified, favorited, or assigned to MIDI");
    const auto bothExtensions = processor->standaloneMidiPresets()->saveAssignments();
    expect(processor->standaloneMidiPresets()->restoreAssignments(*bothExtensions)
           && processor->recallMidiPreset(program + 1) && processor->presetName() == "Legacy Rename",
           "A saved legacy MIDI assignment could not be restored");
    juce::File legacyCopy;
    expect(library.duplicate(copied, "Legacy Rename", legacyCopy).wasOk()
           && legacyCopy.getFileName() == "Legacy Rename (2).ct"
           && processor->importPresetFile(legacyCopy) && processor->routingState().chain == originalChain,
           "Duplicating a legacy rig did not create a working .ct preset");
}
