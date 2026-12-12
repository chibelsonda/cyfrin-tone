#pragma once

#include <juce_audio_formats/juce_audio_formats.h>

#include <functional>

namespace cyfrin
{
// File-job helpers for use outside the audio callback.
bool audioFileJobCancelled();
juce::Result writeAudioFile(const juce::File& destination, juce::AudioFormat& format,
                            const juce::AudioFormatWriterOptions& options,
                            const std::function<juce::Result(juce::AudioFormatWriter&)>& write);
} // namespace cyfrin
