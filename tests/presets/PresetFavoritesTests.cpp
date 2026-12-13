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
    std::vector<juce::File> files;
    expect(favorites.read(files).wasOk() && files.empty(), "Fresh favorite list was not empty");
    expect(favorites.setFavorite(original, true).wasOk() && favorites.setFavorite(original, true).wasOk(),
           "Adding the same favorite twice failed");
    expect(anotherWindow.setFavorite(copy, true).wasOk() && favorites.read(files).wasOk()
           && files == std::vector { copy, original }, "Favorites lost concurrent-window edits or merged distinct paths");
    expect(processor->importPresetFile(files.back()) && processor->presetName() == name, "A favorite could not reopen its rig");
    expect(copy.deleteFile() && anotherWindow.read(files).wasOk() && files.front() == copy
           && !processor->importPresetFile(copy), "A missing preset vanished from favorites or recalled successfully");
    expect(anotherWindow.setFavorite(copy, false).wasOk() && favorites.read(files).wasOk()
           && files == std::vector { original }, "A missing favorite could not be removed");
    expect(favorites.setFavorite(original, false).wasOk() && anotherWindow.read(files).wasOk()
           && files.empty() && original.existsAsFile(), "Removing a favorite deleted or retained the wrong file");

    constexpr auto invalid = "<PresetFavorites version=\"1\"><Preset file=\"relative.cyfrin\"/></PresetFavorites>";
    expect(index.replaceWithText(invalid) && favorites.read(files).failed() && favorites.setFavorite(original, true).failed()
           && index.loadFileAsString() == invalid, "A malformed index was loaded or overwritten by a favorite edit");
}
