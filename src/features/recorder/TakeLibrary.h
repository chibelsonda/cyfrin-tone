#pragma once

#include "features/recorder/TakeAudioFiles.h"

#include <vector>

namespace cyfrin
{
/// Open a supported WAV on a file worker after checking that its last declared frame fits.
std::unique_ptr<juce::MemoryMappedAudioFormatReader> openTakeStem(const juce::File& file);

/// Prefer a validated final WAV over its checkpoint. Reject redirects and mismatched rates
/// during recovery. Pass zero Hz only when a standalone take has no known clock yet.
std::unique_ptr<juce::MemoryMappedAudioFormatReader> openRecoveryStem(const juce::File& finished, double rate);

// Scan immediate child folders in most recently saved order. Call off the audio and message threads.
/// Discover usable saved takes in the selected recording folder on a worker.
std::vector<Recorder::Take> scanSavedTakes(const juce::File& destination);
/// Store a display name atomically without changing the take identity or original audio. Call on a file worker.
juce::Result renameSavedTake(const Recorder::Take& take, const juce::String& name);
/// Copy a completed take under a new identity, excluding project placement journals. Call on a file worker.
TakeFileResult duplicateSavedTake(const Recorder::Take& take, const juce::File& destination);
} // namespace cyfrin
