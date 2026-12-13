#pragma once

#include <juce_core/juce_core.h>

namespace cyfrin
{
struct PresetMetadata
{
    juce::String category;
    juce::StringArray tags;

    static juce::Result parse(const juce::String& category, const juce::String& tags, PresetMetadata& result);
    static PresetMetadata read(const juce::XmlElement& preset);
    void write(juce::XmlElement& preset) const;
};
} // namespace cyfrin
