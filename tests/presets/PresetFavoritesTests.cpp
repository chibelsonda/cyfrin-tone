#include "apps/plugin/Processor.h"
#include "features/presets/PresetFavorites.h"

#include <memory>
#include <stdexcept>

namespace
{
void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}
} // namespace

void runPresetFavoritesTests(const juce::File& folder)
{
    using cyfrin::PresetReference;

    const auto index = folder.getChildFile("Preset Favorites.xml");
    const auto original = folder.getChildFile(juce::String::fromUTF8("Café & Lead.cyfrin"));
    const auto copy = folder.getChildFile("Copies").getChildFile(original.getFileName());
    const auto broken = folder.getChildFile("broken.cyfrin");
    auto processor = std::make_unique<cyfrin::Processor>();
    expect(processor->selectFactoryPreset(0), "Could not create favorite test preset");
    const auto name = processor->presetName();
    juce::MemoryBlock rig;
    processor->getStateInformation(rig);
    expect(original.replaceWithData(rig.getData(), rig.getSize()) && copy.getParentDirectory().createDirectory().wasOk()
           && original.copyFileTo(copy) && broken.replaceWithText("Not a rig"), "Could not write favorite test files");
    expect(processor->selectFactoryPreset(1), "Could not switch away from favorite test preset");
    const auto activeName = processor->presetName();
    const auto activeChain = processor->routingState().chain;
    expect(processor->validatePresetFile(original) && !processor->validatePresetFile(broken)
           && processor->presetName() == activeName && processor->routingState().chain == activeChain,
           "Validating a favorite accepted an invalid file or changed the active rig");

    const cyfrin::PresetFavorites favorites(index), anotherWindow(index);
    std::vector<PresetReference> entries;
    expect(favorites.read(entries).wasOk() && entries.empty(), "Fresh favorite list was not empty");
    const PresetReference first { original }, second { copy };
    expect(favorites.setFavorite(original, true).wasOk() && favorites.setFavorite(original, true).wasOk(),
           "Adding the same favorite twice failed");
    expect(anotherWindow.setFavorite(copy, true).wasOk() && favorites.read(entries).wasOk()
           && entries == std::vector { second, first }, "Favorites lost concurrent-window edits or merged distinct paths");
    expect(processor->importPresetFile(std::get<juce::File>(entries.back())) && processor->presetName() == name,
           "A favorite could not reopen its rig");
    expect(copy.deleteFile() && anotherWindow.read(entries).wasOk() && entries.front() == second
           && !processor->importPresetFile(copy), "A missing preset vanished from favorites or recalled successfully");
    expect(anotherWindow.setFavorite(copy, false).wasOk() && favorites.read(entries).wasOk()
           && entries == std::vector { first }, "A missing favorite could not be removed");

    const auto catalog = cyfrin::studioPresets();
    const PresetReference lead { juce::String::fromUTF8(catalog[0].id) };
    const PresetReference clean { juce::String::fromUTF8(catalog[1].id) };
    juce::XmlElement legacy("PresetFavorites");
    legacy.setAttribute("version", 1);
    legacy.createNewChildElement("Preset")->setAttribute("file", original.getFullPathName());
    legacy.createNewChildElement("Preset")->setAttribute("file", copy.getFullPathName());
    expect(legacy.writeTo(index) && favorites.read(entries).wasOk() && entries == std::vector { first, second },
           "The legacy file-only index did not load in its original order");
    expect(favorites.setFavorite(lead, true).wasOk() && anotherWindow.setFavorite(clean, true).wasOk()
               && favorites.setFavorite(lead, true).wasOk(), "Adding factory favorites or repeating an add failed");
    const auto mixed = juce::parseXML(index);
    expect(mixed && mixed->getIntAttribute("version") == 2 && favorites.read(entries).wasOk()
               && entries == std::vector { clean, lead, first, second },
           "Adding factory presets changed the legacy references or duplicated a factory ID");
    juce::MemoryBlock originalAfter;
    expect(anotherWindow.setFavorite(first, false).wasOk() && favorites.read(entries).wasOk()
               && entries == std::vector { clean, lead, second }
               && original.loadFileAsData(originalAfter) && originalAfter == rig,
           "Removing a saved favorite changed a factory reference or the source file");
    expect(favorites.setFavorite(lead, false).wasOk() && anotherWindow.setFavorite(clean, false).wasOk()
               && anotherWindow.read(entries).wasOk() && entries == std::vector { second },
           "Removing factory favorites changed the remaining saved reference");
    const auto savedOnly = juce::parseXML(index);
    expect(savedOnly && savedOnly->getIntAttribute("version") == 1 && original.existsAsFile(),
           "An index with only saved favorites was no longer readable by older builds");

    constexpr auto invalid = "<PresetFavorites version=\"1\"><Preset file=\"relative.cyfrin\"/></PresetFavorites>";
    expect(index.replaceWithText(invalid) && favorites.read(entries).failed() && favorites.setFavorite(original, true).failed()
           && index.loadFileAsString() == invalid, "A malformed index was loaded or overwritten by a favorite edit");
    constexpr auto duplicate = "<PresetFavorites version=\"2\"><Factory id=\"vesper-lead\"/><Factory id=\"vesper-lead\"/></PresetFavorites>";
    expect(index.replaceWithText(duplicate) && anotherWindow.read(entries).failed()
               && favorites.setFavorite(lead, false).failed() && index.loadFileAsString() == duplicate,
           "Duplicate factory IDs were accepted or a damaged index was overwritten");
}
