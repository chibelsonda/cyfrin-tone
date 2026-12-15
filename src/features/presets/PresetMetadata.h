#pragma once

#include <juce_core/juce_core.h>

namespace cyfrin
{
/// Optional library classification stored as rig XML attributes.
struct PresetMetadata
{
    juce::String category;
    juce::StringArray tags;

    /// Validate editable category and tags and populate the metadata destination on success.
    static juce::Result parse(const juce::String& category, const juce::String& tags, PresetMetadata& result);
    /// Read supported metadata attributes from rig XML.
    static PresetMetadata read(const juce::XmlElement& preset);
    /// Write the library classification attributes into the rig XML.
    void write(juce::XmlElement& preset) const;
};
} // namespace cyfrin
