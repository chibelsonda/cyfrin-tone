#include "apps/plugin/Processor.h"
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

std::unique_ptr<juce::XmlElement> readPreset(const juce::MemoryBlock& data)
{
    auto xml = juce::AudioProcessor::getXmlFromBinary(data.getData(), static_cast<int>(data.getSize()));
    expect(xml && xml->hasTagName("CyfrinTone"), "Expected a rig preset document");
    return xml;
}

juce::MemoryBlock fileData(const juce::File& file)
{
    juce::MemoryBlock data;
    expect(file.loadFileAsData(data), "Could not read preset metadata fixture");
    return data;
}

void checkMetadata(const juce::XmlElement& xml, const juce::String& category, const juce::StringArray& tags)
{
    const auto metadata = cyfrin::PresetMetadata::read(xml);
    expect(metadata.category == category && metadata.tags == tags, "Preset category or tags did not round-trip");
}
} // namespace

void runPresetMetadataTests(const juce::File& folder)
{
    auto processor = std::make_unique<cyfrin::Processor>();
    expect(processor->selectFactoryPreset(0) && processor->insertEffect(cyfrin::Slot::stereoBalance),
           "Could not prepare a rig with metadata");
    const auto chain = processor->routingState().chain;
    juce::MemoryBlock state;
    processor->getStateInformation(state);
    const cyfrin::UserPresets library(folder.getChildFile("Classified"));
    juce::File file;
    expect(library.save("Night Lead", state, file).wasOk(), "Could not save the rig fixture");
    const auto original = readPreset(fileData(file));
    checkMetadata(*original, {}, {});

    const auto category = juce::String::fromUTF8("Fusion & Jazz Café");
    const juce::StringArray tags { "Lead", "Wide Delay", "Live" };
    expect(library.classify(file, " " + category + " ", "Lead, wide Delay, WIDE DELAY, , Live").wasOk(),
           "Could not classify a user preset");
    const juce::StringArray preservedTags { tags[0], "wide Delay", tags[2] };
    const auto classified = fileData(file);
    auto after = readPreset(classified);
    checkMetadata(*after, category, preservedTags);
    cyfrin::PresetMetadata {}.write(*after);
    expect(after->isEquivalentTo(original.get(), true), "Classification changed rig settings, path reference, name, or UUID");

    juce::StringArray tooMany;
    for (int i = 0; i < 17; ++i)
        tooMany.add(juce::String(i));
    expect(library.classify(file, "Two\nlines", "Lead").failed()
           && library.classify(file, category, tooMany.joinIntoString(", ")).failed()
           && fileData(file) == classified, "Rejected metadata changed the saved rig");

    std::vector<cyfrin::UserPresets::Entry> entries;
    expect(library.list(entries).wasOk() && entries.size() == 1 && entries.front().file == file
           && entries.front().metadata.category == category && entries.front().metadata.tags == preservedTags,
           "The User browser did not read the saved classification");
    expect(processor->importPresetFile(file) && processor->routingState().chain == chain, "Classification prevented rig recall");
    juce::MemoryBlock exported;
    processor->getStateInformation(exported);
    checkMetadata(*readPreset(exported), category, preservedTags);
    expect(processor->selectFactoryPreset(1), "Could not switch to a factory preset");
    processor->getStateInformation(state);
    checkMetadata(*readPreset(state), {}, {});
    processor->setStateInformation(exported.getData(), static_cast<int>(exported.getSize()));
    processor->getStateInformation(state);
    checkMetadata(*readPreset(state), category, preservedTags);

    juce::File copy;
    expect(library.rename(file, "Renamed Lead").wasOk() && library.duplicate(file, "Copy", copy).wasOk(),
           "Could not rename and duplicate a classified preset");
    checkMetadata(*readPreset(fileData(file)), category, preservedTags);
    checkMetadata(*readPreset(fileData(copy)), category, preservedTags);
    expect(library.classify(file, {}, {}).wasOk(), "Could not remove classification");
    checkMetadata(*readPreset(fileData(file)), {}, {});
    checkMetadata(*readPreset(fileData(copy)), category, preservedTags);
}
