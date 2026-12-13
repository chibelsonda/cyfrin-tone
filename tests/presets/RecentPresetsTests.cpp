#include "apps/plugin/Processor.h"
#include "features/presets/PresetFiles.h"
#include "features/presets/RecentPresets.h"
#include "features/presets/UserPresets.h"

#include <memory>
#include <stdexcept>
#include <vector>

namespace
{
using cyfrin::RecentPresets;

void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

std::vector<RecentPresets::Entry> history(const RecentPresets& index)
{
    std::vector<RecentPresets::Entry> entries;
    expect(index.read(entries).wasOk(), "Could not read recent preset history");
    return entries;
}
} // namespace

void runRecentPresetsTests(const juce::File& folder)
{
    const auto indexFile = folder.getChildFile("Presets").getChildFile("Recent Presets.xml");
    const RecentPresets first(indexFile), second(indexFile);
    expect(history(first).empty() && !indexFile.exists(), "An empty history was changed by browsing");

    auto processor = std::make_unique<cyfrin::Processor>(first);
    const auto catalog = cyfrin::studioPresets();
    const RecentPresets::Entry lead { juce::String::fromUTF8(catalog[0].id) };
    const RecentPresets::Entry clean { juce::String::fromUTF8(catalog[1].id) };
    expect(processor->selectFactoryPreset(0) && processor->selectFactoryPreset(1) && processor->selectFactoryPreset(0),
           "Could not recall factory presets");
    expect(history(second) == std::vector { lead, clean }, "Factory recall did not order or deduplicate stable IDs");

    const cyfrin::UserPresets library(folder.getChildFile("Managed"));
    juce::MemoryBlock state;
    processor->getStateInformation(state);
    juce::File saved;
    expect(library.save(juce::String::fromUTF8("Café & Stage"), state, saved).wasOk(), "Could not save a Unicode preset fixture");
    const auto missing = folder.getChildFile("Missing.cyfrin");
    const auto invalid = folder.getChildFile("Invalid.cyfrin");
    expect(invalid.replaceWithText("Invalid data"), "Could not create a corrupt preset fixture");
    expect(processor->validatePresetFile(saved) && !processor->importPresetFile(missing)
               && !processor->importPresetFile(invalid) && !processor->selectFactoryPreset(catalog.size()),
           "Unexpected validation or recall result");
    processor->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    expect(history(second) == std::vector { lead, clean }, "A save, failed recall, validation or host restore changed history");

    const RecentPresets::Entry recalled { saved };
    expect(processor->importPresetFile(saved), "Could not recall the saved rig");
    processor.reset();
    expect(library.rename(saved, "Renamed Stage").wasOk() && history(RecentPresets(indexFile)) == std::vector { recalled, lead, clean },
           "Restart or rename changed the stored preset reference");

    const auto midiIndex = folder.getChildFile("MIDI Recent.xml");
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    processor = std::make_unique<cyfrin::Processor>(RecentPresets(midiIndex));
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    expect(processor->assignMidiPreset(24, saved) && processor->recallMidiPreset(24) && processor->recallMidiPreset(1),
           "Could not recall saved and factory presets via standalone MIDI");
    expect(history(RecentPresets(midiIndex)) == std::vector { clean, recalled }, "MIDI recall did not update history");

    for (int i = 0; i < RecentPresets::capacity + 1; ++i)
        expect((i % 2 == 0 ? first : second).remember(juce::String("factory-") + juce::String(i)).wasOk(),
               "Alternating history writers failed");
    const auto capped = history(first);
    expect(capped.size() == RecentPresets::capacity
               && capped.front() == RecentPresets::Entry { juce::String("factory-") + juce::String(RecentPresets::capacity) }
               && capped.back() == RecentPresets::Entry { juce::String("factory-1") },
           "History did not evict the oldest preset at capacity");

    const juce::String malformed = "<RecentPresets version=\"1\"><File path=\"relative.cyfrin\"/></RecentPresets>";
    expect(indexFile.replaceWithText(malformed), "Could not write malformed history fixture");
    auto entries = capped;
    expect(first.read(entries).failed() && entries == capped
               && second.remember(clean).failed() && indexFile.loadFileAsString() == malformed,
           "A malformed history index was accepted or overwritten");
    expect(midiIndex.replaceWithText(malformed) && processor->recallMidiPreset(0)
               && midiIndex.loadFileAsString() == malformed, "An unavailable history index blocked preset recall or got overwritten");
}
