#pragma once

#include <juce_core/juce_core.h>

#include <cstddef>
#include <variant>

namespace cyfrin
{
inline constexpr int rigPresetByteLimit = 64 * 1024;
inline constexpr auto rigPresetExtension = ".ct";
inline constexpr auto legacyRigPresetExtension = ".cyfrin";

// Factory presets use their catalog ID. Saved presets use their file path.
using PresetReference = std::variant<juce::String, juce::File>;

juce::File presetConfigDirectory();
bool isFactoryPresetId(const juce::String& id);
bool hasRigPresetExtension(const juce::String& filename);
juce::String rigPresetFileFilter();
bool isRigPresetPath(const juce::String& path);
bool writePresetFile(const juce::File& file, const void* data, std::size_t size);
} // namespace cyfrin
