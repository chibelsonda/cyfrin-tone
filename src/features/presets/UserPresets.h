#pragma once

#include "features/presets/PresetMetadata.h"

#include <juce_core/juce_core.h>

#include <vector>

namespace cyfrin
{
class UserPresets final
{
public:
    struct Entry
    {
        juce::File file;
        juce::String name;
        PresetMetadata metadata;
    };

    UserPresets();
    explicit UserPresets(juce::File directory);

    const juce::File& directory() const noexcept { return folder; }
    juce::Result list(std::vector<Entry>& entries) const;
    juce::String displayName(const juce::File& file) const;
    juce::Result save(const juce::String& name, const juce::MemoryBlock& rig, juce::File& savedFile) const;
    juce::Result rename(const juce::File& file, const juce::String& name) const;
    juce::Result duplicate(const juce::File& file, const juce::String& name, juce::File& savedFile) const;
    juce::Result classify(const juce::File& file, const juce::String& category, const juce::String& tags) const;

private:
    Entry readEntry(const juce::File& file) const;
    juce::File folder;
};
} // namespace cyfrin
