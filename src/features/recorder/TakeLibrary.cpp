#include "features/recorder/TakeLibrary.h"

#include <algorithm>

namespace cyfrin
{
namespace
{
constexpr auto takeLabelFile = "Take Name.txt";
constexpr auto copyStagingPrefix = ".Take copy work ";
constexpr int maximumLabelLength = 100;
} // namespace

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

std::unique_ptr<juce::MemoryMappedAudioFormatReader> openRecoveryStem(const juce::File& finished, double rate)
{
    const auto checkpoint = finished.getSiblingFile(finished.getFileNameWithoutExtension() + ".partial.wav");
    for (const auto& source : { finished, checkpoint })
        if (!source.isSymbolicLink())
            if (auto reader = openTakeStem(source); reader && (rate == 0.0 || reader->sampleRate == rate))
                return reader;
    return {};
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
        if (child.getFile().getFileName().startsWith(copyStagingPrefix))
            continue;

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
        const auto label = take.folder.getChildFile(takeLabelFile);
        if (!label.isSymbolicLink() && label.existsAsFile() && label.getSize() <= 1024)
            take.label = label.loadFileAsString().replaceCharacters("\r\n\t", "   ").trim().substring(0, maximumLabelLength);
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

juce::Result renameSavedTake(const Recorder::Take& take, const juce::String& name)
{
    const auto label = name.trim();
    const auto file = take.folder.getChildFile(takeLabelFile);
    if (label.isEmpty() || label.length() > maximumLabelLength || label.containsAnyOf("\r\n\t"))
        return juce::Result::fail("Enter a take name between 1 and 100 characters on one line.");
    if (take.folder.isSymbolicLink() || !take.folder.isDirectory() || file.isSymbolicLink())
        return juce::Result::fail("The recording folder or take name is unavailable.");
    juce::TemporaryFile temporary(file);
    if (!temporary.getFile().replaceWithText(label + "\n") || !temporary.overwriteTargetFileWithTemporary())
        return juce::Result::fail("Could not save the take name.");
    return juce::Result::ok();
}

TakeFileResult duplicateSavedTake(const Recorder::Take& take, const juce::File& destination)
{
    if (take.folder.isSymbolicLink() || !take.folder.isDirectory() || destination == take.folder || destination.isAChildOf(take.folder))
        return { juce::Result::fail("Choose a recording library outside the source take."), {} };
    if (take.frames <= 0)
        return { juce::Result::fail("Choose a completed take to duplicate."), {} };
    const auto token = juce::Uuid().toString();
    const auto published = destination.getChildFile("Take copy " + token);
    auto staging = createTakeOutputFolder(destination, copyStagingPrefix + token);
    if (staging.status.failed())
        return staging;
    bool complete = false;
    const auto cleanup = juce::ScopeGuard { [&] { if (!complete) staging.folder.deleteRecursively(); } };
    for (const auto& entry : juce::RangedDirectoryIterator(take.folder, true, "*", juce::File::findFilesAndDirectories,
                                                           juce::File::FollowSymlinks::no))
    {
        if (audioFileJobCancelled())
            return { juce::Result::fail("Copy canceled."), {} };
        const auto source = entry.getFile();
        if (source == take.projectJournalFile())
            continue;
        if (source.isSymbolicLink())
            return { juce::Result::fail("A redirected recording asset cannot be copied: " + source.getFileName()), {} };
        const auto target = staging.folder.getChildFile(source.getRelativePathFrom(take.folder));
        if (source.isDirectory())
        {
            if (const auto created = target.createDirectory(); created.failed())
                return { created, {} };
        }
        else
        {
            const auto bytes = source.getSize();
            const auto changed = source.getLastModificationTime();
            if (target.getParentDirectory().createDirectory().failed() || !source.copyFileTo(target)
                || bytes != source.getSize() || bytes != target.getSize() || changed != source.getLastModificationTime())
                return { juce::Result::fail("Could not copy an unchanged take asset: " + source.getFileName()), {} };
        }
    }
    Recorder::Take duplicate { staging.folder };
    if (const auto renamed = renameSavedTake(duplicate, take.displayName().substring(0, maximumLabelLength - 5) + " copy"); renamed.failed())
        return { renamed, {} };
    if (audioFileJobCancelled())
        return { juce::Result::fail("Copy canceled."), {} };
    if (published.exists() || published.isSymbolicLink() || !staging.folder.moveFileTo(published))
        return { juce::Result::fail("Could not publish the copied take."), {} };
    complete = true;
    return { juce::Result::ok(), published };
}
} // namespace cyfrin
