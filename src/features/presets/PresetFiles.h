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
/// Factory ID or local file identifying a reusable rig preset.
using PresetReference = std::variant<juce::String, juce::File>;

/// Return the application directory for preset-related local indexes.
juce::File presetConfigDirectory();
bool isFactoryPresetId(const juce::String& id);
/// Check recognized current and legacy preset filename extensions.
bool hasRigPresetExtension(const juce::String& filename);
/// Return the preset extension filter used in native file choosers.
juce::String rigPresetFileFilter();
bool isRigPresetPath(const juce::String& path);
/// Publish a binary preset payload to a supported preset file.
bool writePresetFile(const juce::File& file, const void* data, std::size_t size);
} // namespace cyfrin
