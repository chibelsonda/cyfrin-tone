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
    if (!reader || reader->bitsPerSample != 24 || reader->numChannels < 1 || reader->numChannels > 2
        || reader->sampleRate < 8000.0 || reader->sampleRate > 192000.0
        || reader->lengthInSamples > size / (3 * reader->numChannels))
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
        const auto dry = openTakeStem(take.dryFile());
        if (!dry)
            continue;
        const auto wetFile = take.wetFile();
        const auto wet = openTakeStem(wetFile);
        if (!wet || wet->lengthInSamples != dry->lengthInSamples || wet->sampleRate != dry->sampleRate)
            continue;

        take.frames = dry->lengthInSamples;
        take.sampleRate = static_cast<int>(dry->sampleRate);
        if (const auto mix = openTakeStem(take.practiceMixFile()))
            take.hasPracticeMix = mix->numChannels == 2 && mix->lengthInSamples == take.frames && mix->sampleRate == take.sampleRate;
        entries.push_back({ std::move(take), wetFile.getLastModificationTime() });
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
