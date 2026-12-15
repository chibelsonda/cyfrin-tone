#pragma once

#include "features/recorder/TakeAudioFiles.h"

namespace cyfrin
{
/// Track selection for a take audio export.
enum class TakeStems { dry, processed, both, backing, practiceMix, microphone, cameraMicrophone, inputGainDI };
/// Supported destination codecs for offline take audio.
enum class TakeExportFormat { wav, flac, mp3 };

/// Selected stems, file format, depth, and non-destructive export settings.
struct TakeExportOptions
{
    TakeStems stems = TakeStems::both;
    TakeExportFormat format = TakeExportFormat::wav;
    int bitsPerSample = 24;
    TakeEdit edit;
};

// Run on a worker. The returned folder contains a new export of the requested stems.
/// Write the selected edited stems on a worker with optional progress and cancellation.
TakeFileResult exportTake(const Recorder::Take& take, const juce::File& destination, TakeExportOptions options,
                          const ExportControl& control = {});
} // namespace cyfrin
