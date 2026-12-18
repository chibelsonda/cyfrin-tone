#pragma once

#include <juce_audio_formats/juce_audio_formats.h>

#include <functional>

namespace cyfrin
{
/// File-worker state retained through encoder destruction. Read after releasing the writer
/// to include the last header rewrite, flush status and maximum written byte position.
struct AudioOutputStatus
{
    bool ok = true;
    juce::int64 size = 0;
};

/// Open a checked output stream outside the audio callback. The encoder owns the stream
/// and shares the result with its caller on the same file worker. Check failedToOpen()
/// before transferring ownership. Supply a fresh status for each output file.
std::unique_ptr<juce::FileOutputStream> openCheckedAudioStream(const juce::File& file,
                                                              std::shared_ptr<AudioOutputStatus> status);

/// Check cancellation for the current offline audio write operation.
bool audioFileJobCancelled();
/// Create a writer for the requested format and publish the completed output only after the write succeeds.
juce::Result writeAudioFile(const juce::File& destination, juce::AudioFormat& format,
                            const juce::AudioFormatWriterOptions& options,
                            const std::function<juce::Result(juce::AudioFormatWriter&)>& write);
} // namespace cyfrin
