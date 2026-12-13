#pragma once

#include "features/recorder/TakeAudioFiles.h"

namespace cyfrin
{
enum class TakeStems { dry, processed, both, backing, practiceMix, microphone, cameraMicrophone, inputGainDI };
enum class TakeExportFormat { wav, flac, mp3 };

struct TakeExportOptions
{
    TakeStems stems = TakeStems::both;
    TakeExportFormat format = TakeExportFormat::wav;
    int bitsPerSample = 24;
    TakeEdit edit;
};

// Run on a worker. The returned folder contains a new export of the requested stems.
TakeFileResult exportTake(const Recorder::Take& take, const juce::File& destination, TakeExportOptions options,
                          const ExportControl& control = {});
} // namespace cyfrin
