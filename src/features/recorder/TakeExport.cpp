#include "features/recorder/TakeExport.h"

#include <algorithm>
#include <utility>
#include <vector>

namespace cyfrin
{
namespace
{
struct StemExport
{
    juce::File source, temporary, target;
    bool published = false;
};

juce::Result encodeStem(const Recorder::Take& take, const StemExport& stem,
                        juce::AudioFormat& format, int bits, int compression)
{
    const auto input = openTakeInput(take, stem.source);
    if (!input.reader)
        return juce::Result::fail("Missing or changed stem: " + stem.source.getFileName());

    const auto options = juce::AudioFormatWriterOptions{}
        .withSampleRate(input.reader->sampleRate).withNumChannels(static_cast<int>(input.reader->numChannels))
        .withBitsPerSample(bits).withQualityOptionIndex(compression);
    const auto result = writeAudioFile(stem.temporary, format, options, [&](juce::AudioFormatWriter& writer)
    {
        constexpr int blockSize = 16384;
        for (juce::int64 offset = 0; offset < take.frames; offset += blockSize)
        {
            if (audioFileJobCancelled())
                return juce::Result::fail("Export canceled.");
            const auto frames = std::min<juce::int64>(blockSize, take.frames - offset);
            if (!writer.writeFromAudioReader(*input.reader, offset, frames) || input.stream->getStatus().failed())
                return juce::Result::fail("Could not encode " + stem.source.getFileName());
        }
        return juce::Result::ok();
    });
    if (result.failed())
        return result;
    if (!input.unchanged())
        return juce::Result::fail("The source changed during export. Refresh saved takes and try again.");
    return juce::Result::ok();
}
} // namespace

TakeFileResult exportTake(const Recorder::Take& take, const juce::File& destination, TakeExportOptions options)
{
    if (options.bitsPerSample != 16 && options.bitsPerSample != 24)
        return { juce::Result::fail("Choose 16-bit or 24-bit export."), {} };

    juce::WavAudioFormat wav;
    juce::FlacAudioFormat flac;
    const auto losslessCompressed = options.format == TakeExportFormat::flac;
    if (losslessCompressed && !flac.getPossibleSampleRates().contains(take.sampleRate))
        return { juce::Result::fail("Choose WAV to export at this take's sample rate."), {} };
    auto& format = losslessCompressed ? static_cast<juce::AudioFormat&>(flac) : wav;
    const juce::String extension = losslessCompressed ? ".flac" : ".wav";
    const auto name = take.folder.getFileName() + (losslessCompressed ? " - FLAC " : " - WAV ")
        + juce::String(options.bitsPerSample) + "-bit export";

    auto output = createTakeOutputFolder(destination, name);
    if (output.status.failed())
        return output;
    auto& folder = output.folder;

    std::vector<StemExport> stems;
    const auto cleanup = juce::ScopeGuard { [&]
    {
        if (folder == juce::File {})
            return;
        for (const auto& stem : stems)
        {
            stem.temporary.deleteFile();
            if (stem.published)
                stem.target.deleteFile();
        }
        folder.deleteFile();
    } };

    const auto addStem = [&](const juce::File& source)
    {
        const auto base = source.getFileNameWithoutExtension() + " - Export";
        stems.push_back({ source, folder.getChildFile(base + ".partial"), folder.getChildFile(base + extension) });
    };
    if (options.stems != TakeStems::processed)
        addStem(take.dryFile());
    if (options.stems != TakeStems::dry)
        addStem(take.wetFile());

    for (const auto& stem : stems)
        if (const auto result = encodeStem(take, stem, format, options.bitsPerSample, losslessCompressed ? 5 : 0); result.failed())
            return { result, {} };

    if (audioFileJobCancelled())
        return { juce::Result::fail("Export canceled."), {} };
    for (auto& stem : stems)
    {
        if (stem.target.exists() || !stem.temporary.moveFileTo(stem.target))
            return { juce::Result::fail("Could not finish the export in " + folder.getFullPathName()), {} };
        stem.published = true;
    }

    return { juce::Result::ok(), std::exchange(folder, {}) };
}
} // namespace cyfrin
