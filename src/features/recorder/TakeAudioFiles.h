#pragma once

#include "features/recorder/Recorder.h"
#include "infrastructure/devices/AudioFileWriter.h"

namespace cyfrin
{
struct TakeFileResult
{
    juce::Result status;
    juce::File folder;
    juce::String warning {};
};

struct TakeStemInput
{
    std::unique_ptr<juce::AudioFormatReader> reader;
    const juce::FileInputStream* stream = nullptr; // Owned by reader.
    juce::int64 size = 0;
    juce::Time modified;

    bool unchanged() const;
};

// These helpers perform disk I/O and are called from a worker.
TakeStemInput openTakeInput(const Recorder::Take& take, const juce::File& source);
TakeFileResult createTakeOutputFolder(const juce::File& destination, const juce::String& name);
} // namespace cyfrin
