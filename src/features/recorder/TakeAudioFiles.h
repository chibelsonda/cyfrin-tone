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

/// Reader and source information used to detect changes during export or recovery.
struct TakeStemInput
{
    std::unique_ptr<juce::AudioFormatReader> reader;
    const juce::FileInputStream* stream = nullptr; // Owned by reader.
    juce::int64 size = 0;
    juce::Time modified;

    /// Compare file length and modification time while the owning reader is open.
    bool unchanged() const;
};

// These helpers perform disk I/O and are called from a worker.
/// Open a stem only when it is consistent with the saved take.
TakeStemInput openTakeInput(const Recorder::Take& take, const juce::File& source);
/// Prepare an output folder for a take file operation.
TakeFileResult createTakeOutputFolder(const juce::File& destination, const juce::String& name);
/// Expected audio from a validated placement journal. Names select known Recorder stems
/// and are never interpreted as paths. Input count includes slots whose DI was disabled.
struct ProjectRecoveryAudio
{
    int sampleRate = 0, inputCount = 0;
    juce::StringArray stems;
};

/// Recover the common readable WAV prefix on a file worker without modifying originals.
/// @param project Optional project clock and selected stems. Standalone takes infer the rate
/// from the first readable source and still require a usable guitar stream.
TakeFileResult recoverTakeAudio(const juce::File& sourceFolder, const juce::File& destination,
                                const ProjectRecoveryAudio* project = nullptr);
/// Read the take's non-destructive edit sidecar.
juce::Result loadTakeEdit(const Recorder::Take& take, TakeEdit& edit);
/// Persist the current non-destructive edit sidecar.
juce::Result saveTakeEdit(const Recorder::Take& take, const TakeEdit& edit);
/// Wrap a stem reader with the take's trim, fades, gain, and optional sample advance.
std::unique_ptr<juce::AudioFormatReader> openEditedTakeReader(std::unique_ptr<juce::AudioFormatReader> source,
                                                           const TakeEdit& edit, std::int64_t originalFrames, int sourceAdvance = 0);
} // namespace cyfrin
