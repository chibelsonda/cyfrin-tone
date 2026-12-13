#include "features/recorder/TakeLibrary.h"

#include <algorithm>

namespace cyfrin
{
std::unique_ptr<juce::MemoryMappedAudioFormatReader> openTakeStem(const juce::File& file)
{
    if (!file.existsAsFile())
        return {};
    const auto size = file.getSize();
    if (size < 44)
        return {};

    std::unique_ptr<juce::MemoryMappedAudioFormatReader> reader(juce::WavAudioFormat().createMemoryMappedReader(file));
    if (!reader || (reader->bitsPerSample != 16 && reader->bitsPerSample != 24 && reader->bitsPerSample != 32)
        || reader->numChannels < 1 || reader->numChannels > 2 || reader->lengthInSamples <= 0
        || reader->sampleRate < 8000.0 || reader->sampleRate > 192000.0
        || reader->lengthInSamples > size / (reader->bitsPerSample / 8 * reader->numChannels))
        return {};

    // WAV headers can still declare a full take after a file has been truncated.
    const auto lastFrame = reader->lengthInSamples - 1;
    if (!reader->mapSectionOfFile({ lastFrame, lastFrame + 1 }) || !reader->getMappedSection().contains(lastFrame))
        return {};
    return reader;
}

std::vector<Recorder::Take> scanSavedTakes(const juce::File& destination)
{
    struct Entry
    {
        Recorder::Take take;
        juce::Time modified;
    };

    std::vector<Entry> entries;
    const auto* job = juce::ThreadPoolJob::getCurrentThreadPoolJob();
    for (const auto& child : juce::RangedDirectoryIterator(destination, false, "*", juce::File::findDirectories,
                                                           juce::File::FollowSymlinks::no))
    {
        if (job != nullptr && job->shouldExit())
            return {};

        Recorder::Take take { child.getFile() };
        const auto manifest = take.folder.getChildFile("Take.json");
        if (manifest.existsAsFile())
        {
            if (manifest.getSize() > 4096)
                continue;
            const auto state = juce::JSON::parse(manifest.loadFileAsString());
            const auto* metadata = state.getDynamicObject();
            if (metadata == nullptr || !metadata->getProperty("version").isInt()
                || static_cast<int>(metadata->getProperty("version")) != 1)
                continue;
            const auto guitar = metadata->getProperty("guitar").toString();
            if (guitar != "dry" && guitar != "processed")
                continue;
            take.hasDry = guitar == "dry";
            take.hasProcessed = guitar == "processed";
        }
        const auto dry = take.hasDry ? openTakeStem(take.dryFile()) : nullptr;
        const auto wetFile = take.wetFile();
        const auto wet = take.hasProcessed ? openTakeStem(wetFile) : nullptr;
        const auto* main = dry ? dry.get() : wet.get();
        if (main == nullptr || (take.hasDry && !dry) || (take.hasProcessed && !wet)
            || (dry && wet && (wet->lengthInSamples != dry->lengthInSamples || wet->sampleRate != dry->sampleRate)))
            continue;

        take.frames = main->lengthInSamples;
        take.sampleRate = static_cast<int>(main->sampleRate);
        if (const auto mix = openTakeStem(take.practiceMixFile()))
            take.hasPracticeMix = mix->numChannels == 2 && mix->lengthInSamples == take.frames && mix->sampleRate == take.sampleRate;
        if (const auto track = openTakeStem(take.backingFile()))
            take.hasBackingTrack = track->numChannels == 2 && track->lengthInSamples == take.frames && track->sampleRate == take.sampleRate;
        if (const auto mic = openTakeStem(take.microphoneFile()))
            take.hasMicrophone = mic->numChannels == 1 && mic->lengthInSamples == take.frames && mic->sampleRate == take.sampleRate;
        if (const auto mic = openTakeStem(take.cameraMicrophoneFile()))
            take.hasCameraMicrophone = mic->lengthInSamples == take.frames && mic->sampleRate == take.sampleRate;
        if (!take.hasCameraMicrophone && !take.cameraMicrophoneFile().exists() && hasPerformanceVideoTimeline(take.folder))
        {
            VideoTimeline timing;
            take.canRecoverCameraMicrophone = readPerformanceVideoTimeline(take.folder, timing).wasOk()
                && timing.sampleRate == take.sampleRate && timing.frames == take.frames && timing.microphoneBits > 0;
        }
        if (const auto inputGain = openTakeStem(take.inputGainFile()))
            take.hasInputGainDI = inputGain->lengthInSamples == take.frames && inputGain->sampleRate == take.sampleRate;
        const auto mod = (take.hasProcessed ? wetFile : take.dryFile()).getLastModificationTime();
        entries.push_back({ std::move(take), mod });
    }
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b)
    {
        if (a.modified != b.modified)
            return a.modified > b.modified;
        return a.take.folder.getFileName().compare(b.take.folder.getFileName()) > 0;
    });

    std::vector<Recorder::Take> takes;
    takes.reserve(entries.size());
    for (auto& entry : entries)
        takes.push_back(std::move(entry.take));
    return takes;
}
} // namespace cyfrin
