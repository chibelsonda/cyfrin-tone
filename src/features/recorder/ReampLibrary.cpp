#include "features/recorder/ReampLibrary.h"
#include "features/recorder/TakeAudioFiles.h"
#include "features/recorder/TakeLibrary.h"

#include <juce_cryptography/juce_cryptography.h>

#include <algorithm>

namespace cyfrin
{
namespace
{
juce::File linkFolder(const Recorder::Take& take)
{
    return take.folder.getChildFile("Reamp links");
}

bool isLegacyReampFolder(const juce::String& name, const juce::String& base)
{
    if (name == base)
        return true;
    if (!name.startsWith(base + " (") || !name.endsWithChar(')'))
        return false;
    const auto suffix = name.substring(base.length() + 2, name.length() - 1);
    return suffix.isNotEmpty() && suffix.containsOnly("0123456789");
}
} // namespace

int savedReampTailSeconds(const Recorder::Take& take, const juce::File& file)
{
    const auto reader = openTakeStem(file);
    if (!reader || reader->numChannels != 2 || take.sampleRate <= 0 || reader->sampleRate != take.sampleRate)
        return 0;
    const auto frames = reader->lengthInSamples - take.frames;
    const auto seconds = frames / take.sampleRate;
    return frames % take.sampleRate == 0 && seconds >= reampTailSeconds && seconds <= maximumReampTailSeconds
        ? static_cast<int>(seconds) : 0;
}

bool isReampForTake(const Recorder::Take& take, const juce::File& file)
{
    return savedReampTailSeconds(take, file) != 0;
}

ReampLink linkReampVersion(const Recorder::Take& take, const juce::File& file)
{
    if (!isReampForTake(take, file))
        return ReampLink::incompatible;
    if (!take.folder.isDirectory())
        return ReampLink::sessionOnly;

    const auto parent = take.folder.getParentDirectory();
    const auto storedPath = file.isAChildOf(parent) ? file.getRelativePathFrom(parent) : file.getFullPathName();
    const auto bytes = storedPath.toUTF8();
    const auto hash = juce::SHA256(bytes.getAddress(), storedPath.getNumBytesAsUTF8()).toHexString();
    const auto links = linkFolder(take);
    if (!links.isDirectory() && (links.createDirectory().failed() && !links.isDirectory()))
        return ReampLink::sessionOnly;
    return links.getChildFile(hash + ".link").replaceWithText(storedPath) ? ReampLink::saved : ReampLink::sessionOnly;
}

std::vector<juce::File> scanReampVersions(const Recorder::Take& take, std::span<const juce::File> sessionFiles)
{
    struct Version
    {
        juce::File file;
        juce::Time modified;
    };
    std::vector<Version> versions;
    const auto add = [&](const juce::File& file)
    {
        if (std::none_of(versions.begin(), versions.end(), [&](const Version& version) { return version.file == file; })
            && isReampForTake(take, file))
            versions.push_back({ file, file.getLastModificationTime() });
    };

    const auto parent = take.folder.getParentDirectory();
    for (const auto& entry : juce::RangedDirectoryIterator(linkFolder(take), false, "*.link", juce::File::findFiles,
                                                           juce::File::FollowSymlinks::no))
    {
        if (audioFileJobCancelled())
            return {};
        const auto link = entry.getFile();
        const auto size = link.getSize();
        if (size <= 0 || size > 32768)
            continue;
        const auto path = link.loadFileAsString();
        if (path.isNotEmpty())
            add(juce::File::isAbsolutePath(path) ? juce::File(path) : parent.getChildFile(path));
    }

    const auto base = take.folder.getFileName() + " - Reamped";
    for (const auto& entry : juce::RangedDirectoryIterator(parent, false, "*", juce::File::findDirectories,
                                                           juce::File::FollowSymlinks::no))
    {
        if (audioFileJobCancelled())
            return {};
        if (isLegacyReampFolder(entry.getFile().getFileName(), base))
            add(entry.getFile().getChildFile("Reamped.wav"));
    }
    for (const auto& file : sessionFiles)
        add(file);

    std::sort(versions.begin(), versions.end(), [](const Version& a, const Version& b)
    {
        if (a.modified != b.modified)
            return a.modified < b.modified;
        return a.file.getFullPathName().compareNatural(b.file.getFullPathName()) < 0;
    });
    std::vector<juce::File> files;
    files.reserve(versions.size());
    for (auto& version : versions)
        files.push_back(std::move(version.file));
    return files;
}
} // namespace cyfrin
