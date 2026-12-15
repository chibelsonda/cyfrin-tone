#pragma once

#include <juce_core/juce_core.h>

#include <filesystem>

namespace cyfrin
{
struct Wave;

/// Bridge JUCE file names to the Unicode-aware portable WAV decoder.
std::filesystem::path namWavePath(const juce::File& file);

/// Save a completed mono 48 kHz return as 24-bit PCM using a temporary file on a worker.
/// Reject a destination that refers to the original training WAV.
juce::Result saveNamResponse(const juce::File& source, const juce::File& destination, const Wave& response);
} // namespace cyfrin
