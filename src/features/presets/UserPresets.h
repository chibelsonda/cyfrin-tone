#pragma once

#include "features/presets/PresetMetadata.h"

#include <juce_core/juce_core.h>

#include <vector>

namespace cyfrin
{
/**
 * @brief Manages named user rig files and their classification metadata.
 *
 * Rename keeps the file path so favorites and MIDI mappings can still recall
 * the preset. Duplicate writes a new rig with a new identity. File operations
 * may block and belong outside the audio callback.
 */
class UserPresets final
{
public:
    /// Saved rig browser information with its file, identity, and metadata.
    struct Entry
    {
        juce::File file;
        juce::String name;
        PresetMetadata metadata;
    };

    UserPresets();
    explicit UserPresets(juce::File directory);

    const juce::File& directory() const noexcept { return folder; }
    /// Read and validate local preset entries for the browser.
    juce::Result list(std::vector<Entry>& entries) const;
    juce::String displayName(const juce::File& file) const;
    /// Write the rig payload to a named user preset and return the published path.
    juce::Result save(const juce::String& name, const juce::MemoryBlock& rig, juce::File& savedFile) const;
    /// Update the preset name and publish it using the new filename.
    juce::Result rename(const juce::File& file, const juce::String& name) const;
    /// Create a named copy of the supplied preset and return the new file.
    juce::Result duplicate(const juce::File& file, const juce::String& name, juce::File& savedFile) const;
    /// Update the saved category and tags for a user preset.
    juce::Result classify(const juce::File& file, const juce::String& category, const juce::String& tags) const;

private:
    Entry readEntry(const juce::File& file) const;
    juce::File folder;
};
} // namespace cyfrin
