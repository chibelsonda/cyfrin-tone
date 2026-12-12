#pragma once

#include "features/recorder/Recorder.h"

#include <vector>

namespace cyfrin
{
// Validate the header and check that the last declared frame fits in the file.
std::unique_ptr<juce::MemoryMappedAudioFormatReader> openTakeStem(const juce::File& file);

// Scan immediate child folders in most recently saved order. Call off the audio and message threads.
std::vector<Recorder::Take> scanSavedTakes(const juce::File& destination);
} // namespace cyfrin
