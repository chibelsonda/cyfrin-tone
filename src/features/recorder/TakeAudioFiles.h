#pragma once

#include "features/recorder/Recorder.h"
#include "features/recorder/TakeEdit.h"
#include "infrastructure/devices/AudioFileWriter.h"

namespace cyfrin
{
/// Result and relevant destination files or folder for a take file operation.
struct TakeFileResult
{
    juce::Result status;
    juce::File folder;
    juce::String warning {};
};

/// Opened take reader and source information used to detect changes during an export.
struct TakeStemInput
{
    std::unique_ptr<juce::AudioFormatReader> reader;
    const juce::FileInputStream* stream = nullptr; // Owned by reader.
    juce::int64 size = 0;
    juce::Time modified;

    bool unchanged() const;
};

// These helpers perform disk I/O and are called from a worker.
/// Open a stem only when it is consistent with the saved take.
TakeStemInput openTakeInput(const Recorder::Take& take, const juce::File& source);
/// Prepare an output folder for a take file operation.
TakeFileResult createTakeOutputFolder(const juce::File& destination, const juce::String& name);
/// Recover available incomplete WAV files without editing the originals.
/// @param arrangementInputs Number of extra input stems named by a validated project journal.
TakeFileResult recoverTakeAudio(const juce::File& sourceFolder, const juce::File& destination, int arrangementInputs = 0);
/// Read the take's non-destructive edit sidecar.
juce::Result loadTakeEdit(const Recorder::Take& take, TakeEdit& edit);
/// Persist the current non-destructive edit sidecar.
juce::Result saveTakeEdit(const Recorder::Take& take, const TakeEdit& edit);
/// Wrap a stem reader with the take's trim, fades, gain, and optional sample advance.
std::unique_ptr<juce::AudioFormatReader> openEditedTakeReader(std::unique_ptr<juce::AudioFormatReader> source,
                                                           const TakeEdit& edit, std::int64_t originalFrames, int sourceAdvance = 0);
} // namespace cyfrin
