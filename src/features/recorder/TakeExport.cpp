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
    TakeTrack track;
    bool published = false;
};

juce::Result encodeStem(const Recorder::Take& take, const StemExport& stem,
                        juce::AudioFormat& format, TakeExportOptions settings, const ExportControl& control)
{
    settings.edit = settings.edit.forTrack(stem.track);
    auto input = openTakeInput(take, stem.source);
    if (!input.reader)
        return juce::Result::fail("Missing or changed stem: " + stem.source.getFileName());

    const auto options = juce::AudioFormatWriterOptions{}
        .withSampleRate(input.reader->sampleRate).withNumChannels(static_cast<int>(input.reader->numChannels))
        .withBitsPerSample(settings.bitsPerSample).withQualityOptionIndex(settings.format == TakeExportFormat::flac ? 5 : 0);
    const auto write = [&](juce::AudioFormatWriter& writer)
    {
        constexpr int blockSize = 16384;
        auto offset = settings.edit.start;
        auto end = settings.edit.endFrame(take.frames);
        auto* reader = input.reader.get();
        if (settings.edit.gainDb != 0.0f || settings.edit.fadeIn != 0 || settings.edit.fadeOut != 0)
        {
            input.reader = openEditedTakeReader(std::move(input.reader), settings.edit, take.frames);
            if (!input.reader)
                return juce::Result::fail("Could not apply the take edit.");
            reader = input.reader.get();
            offset = 0;
            end = reader->lengthInSamples;
        }
        const auto start = offset;
        const auto length = end - start;
        for (; offset < end; offset += blockSize)
        {
            if (control.canceled())
                return juce::Result::fail("Export canceled.");
            const auto frames = static_cast<int>(std::min<std::int64_t>(blockSize, end - offset));
            if (!writer.writeFromAudioReader(*reader, offset, frames) || input.stream->getStatus().failed())
                return juce::Result::fail("Could not encode " + stem.source.getFileName());
            control.progress(static_cast<float>(offset - start + frames) / length);
        }
        return juce::Result::ok();
    };
    const auto result = settings.format == TakeExportFormat::mp3
        ? encodeTakeMp3(stem.source, stem.temporary, settings.edit, take.sampleRate, take.frames, control)
        : writeAudioFile(stem.temporary, format, options, write);
    if (result.failed())
        return result;
    if (!input.unchanged())
        return juce::Result::fail("The source changed during export. Refresh saved takes and try again.");
    return juce::Result::ok();
}
} // namespace

TakeFileResult exportTake(const Recorder::Take& take, const juce::File& destination, TakeExportOptions options,
                          const ExportControl& control)
{
    const auto canceled = [&] { return audioFileJobCancelled() || (control.canceled && control.canceled()); };
    if (canceled())
        return { juce::Result::fail("Export canceled."), {} };
    if (!options.edit.valid(take.frames))
        return { juce::Result::fail("The take's edit is outside the original recording."), {} };
    if (options.format != TakeExportFormat::mp3 && options.bitsPerSample != 16 && options.bitsPerSample != 24
        && !(options.format == TakeExportFormat::wav && options.bitsPerSample == 32))
        return { juce::Result::fail("Choose 16- or 24-bit WAV or FLAC, or 32-bit float WAV."), {} };

    juce::WavAudioFormat wav;
    juce::FlacAudioFormat flac;
    const auto losslessCompressed = options.format == TakeExportFormat::flac;
    const auto mp3 = options.format == TakeExportFormat::mp3;
    if (losslessCompressed && !flac.getPossibleSampleRates().contains(take.sampleRate))
        return { juce::Result::fail("Choose WAV to export at this take's sample rate."), {} };
    auto& format = losslessCompressed ? static_cast<juce::AudioFormat&>(flac) : wav;
    const juce::String extension = mp3 ? ".mp3" : losslessCompressed ? ".flac" : ".wav";
    const auto formatLabel = mp3 ? juce::String("MP3") : juce::String(losslessCompressed ? "FLAC " : "WAV ")
        + juce::String(options.bitsPerSample) + "-bit";
    const auto name = take.folder.getFileName() + " - " + formatLabel + " export";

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

    const auto addStem = [&](const juce::File& source, TakeTrack track)
    {
        const auto base = source.getFileNameWithoutExtension() + " - Export";
        stems.push_back({ source, folder.getChildFile(base + ".partial"), folder.getChildFile(base + extension), track });
    };
    if (options.stems == TakeStems::both || options.stems == TakeStems::dry)
        addStem(take.dryFile(), TakeTrack::dry);
    if (options.stems == TakeStems::both || options.stems == TakeStems::processed)
        addStem(take.wetFile(), TakeTrack::processed);
    if (options.stems == TakeStems::backing)
        addStem(take.backingFile(), TakeTrack::backing);
    if (options.stems == TakeStems::practiceMix)
        addStem(take.practiceMixFile(), TakeTrack::practiceMix);
    if (options.stems == TakeStems::microphone)
        addStem(take.microphoneFile(), TakeTrack::microphone);
    if (options.stems == TakeStems::cameraMicrophone)
        addStem(take.cameraMicrophoneFile(), TakeTrack::cameraMicrophone);
    if (options.stems == TakeStems::inputGainDI)
        addStem(take.inputGainFile(), TakeTrack::inputGainDI);

    for (std::size_t index = 0; index < stems.size(); ++index)
    {
        const ExportControl stemControl { canceled, [&](float progress)
        {
            if (control.progress)
                control.progress(0.99f * (static_cast<float>(index) + progress) / static_cast<float>(stems.size()));
        } };
        if (const auto result = encodeStem(take, stems[index], format, options, stemControl); result.failed())
            return { result, {} };
        stemControl.progress(1.0f);
    }

    if (canceled())
        return { juce::Result::fail("Export canceled."), {} };
    for (auto& stem : stems)
    {
        if (stem.target.exists() || !stem.temporary.moveFileTo(stem.target))
            return { juce::Result::fail("Could not finish the export in " + folder.getFullPathName()), {} };
        stem.published = true;
    }

    if (control.progress)
        control.progress(1.0f);
    return { juce::Result::ok(), std::exchange(folder, {}) };
}
} // namespace cyfrin
