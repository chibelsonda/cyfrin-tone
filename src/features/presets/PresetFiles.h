#pragma once

#include <juce_core/juce_core.h>

#include <cstddef>

namespace cyfrin
{
inline constexpr int rigPresetByteLimit = 64 * 1024;

juce::File presetConfigDirectory();
bool writePresetFile(const juce::File& file, const void* data, std::size_t size);
} // namespace cyfrin
