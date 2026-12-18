#include "features/recorder/PortableProject.h"

#include "features/recorder/PortableRigAssets.h"
#include "features/recorder/Recorder.h"
#include "features/recorder/TakeAutomation.h"
#include "infrastructure/devices/AudioFilePlayer.h"
#include "infrastructure/devices/AudioFileWriter.h"

#include <array>
#include <filesystem>
#include <limits>
#include <map>
#include <set>

namespace cyfrin
{
namespace
{
/// Work item for an unchanged source file and its relative destination inside the new project.
struct ProjectCopyFile
{
    juce::File source;
    juce::String relativePath;
    juce::int64 bytes = 0;
    juce::Time modified;
};

/// Associated source take and the longest available source WAV, measured in take frames.
struct ProjectTakeFiles
{
    juce::File folder;
    std::int64_t frames = 0;
};

/// Honor both the export dialog and cancellation of the current JUCE worker job.
bool canceled(const ExportControl& control)
{
    return audioFileJobCancelled() || (control.canceled && control.canceled());
}

/// Create the destination exclusively. An existing project or other folder may never be reused.
bool createProjectDestination(const juce::File& file)
{
    const auto& path = file.getFullPathName();
   #if JUCE_WINDOWS
    const std::filesystem::path nativePath(path.toWideCharPointer());
   #else
    const std::filesystem::path nativePath(path.toStdString());
   #endif
    std::error_code error;
    return std::filesystem::create_directory(nativePath, error);
}

/// Copy one source using bounded memory and check its size and timestamp again after the last block.
juce::Result copyProjectFile(const ProjectCopyFile& file, const juce::File& destination,
                             const ExportControl& control, std::span<char> buffer,
                             juce::int64& copied, juce::int64 total)
{
    const auto output = destination.getChildFile(file.relativePath);
    if (file.source.isSymbolicLink() || output.exists() || output.isSymbolicLink())
        return juce::Result::fail("Invalid or duplicate project copy path: " + file.relativePath);
    if (const auto result = output.getParentDirectory().createDirectory(); result.failed())
        return result;
    juce::FileInputStream input(file.source);
    juce::FileOutputStream writer(output);
    if (!input.openedOk() || !writer.openedOk() || input.getTotalLength() != file.bytes)
        return juce::Result::fail("Could not copy " + file.relativePath);
    for (auto remaining = file.bytes; remaining > 0;)
    {
        if (canceled(control))
            return juce::Result::fail("Export canceled.");
        const auto block = static_cast<int>(std::min(remaining, static_cast<juce::int64>(buffer.size())));
        if (input.read(buffer.data(), block) != block || !writer.write(buffer.data(), static_cast<std::size_t>(block)))
            return juce::Result::fail("Copy failed for " + file.relativePath);
        copied += block;
        remaining -= block;
        if (control.progress && total > 0)
            control.progress(0.10f + 0.89f * static_cast<float>(copied) / static_cast<float>(total));
    }
    writer.flush();
    if (writer.getStatus().failed() || input.getStatus().failed()
        || file.source.getSize() != file.bytes || file.source.getLastModificationTime() != file.modified)
        return juce::Result::fail("A project source changed or could not be copied: " + file.relativePath);
    return juce::Result::ok();
}

/// Rebuild the automation sidecar using only assets stored next to the copied take.
juce::Result packageAutomation(const ProjectTakeFiles& take, const juce::File& destination, bool allowExternal,
                               const ExportControl& control)
{
    const auto source = take.folder.getChildFile("Rig Automation.json");
    if (!source.exists() && !source.isSymbolicLink())
        return juce::Result::ok();
    if (source.isSymbolicLink() || take.frames <= 0)
        return juce::Result::fail("Invalid automation for " + take.folder.getFileName());
    std::vector<TakeAutomationEvent> events;
    std::vector<TakeRoutingEvent> routing;
    std::vector<TakeAssetEvent> assets;
    if (const auto result = readTakeAutomation(source, take.frames, events, &routing, &assets); result.failed())
        return result;
    for (auto& event : assets)
    {
        if (canceled(control))
            return juce::Result::fail("Export canceled.");
        if (event.source == juce::File {})
            continue;
        if (!allowExternal && !event.packaged)
            return juce::Result::fail("The take automation references external rig assets. "
                                     "Select the option to include them if you have permission to share them.");
        if (!event.sourceMatches())
            return juce::Result::fail("A recorded rig asset is missing or changed: " + event.source.getFileName());
        juce::File copied;
        const auto result = packageRigAsset(event.source, destination, event.slot, allowExternal, event.packaged, copied);
        if (result.failed())
            return result;
        event.source = std::move(copied);
        event.sourceBytes = event.source.getSize();
        event.sourceModified = {};
        event.packaged = true;
    }
    return writeTakeAutomation(destination.getChildFile(source.getFileName()), events, routing, assets, true);
}
} // namespace

juce::Result exportPortableProject(const RecordingProject& project, const juce::File& destination,
                                  bool allowExternalRigAssets, const ExportControl& control)
{
    if (canceled(control))
        return juce::Result::fail("Export canceled.");
    if (const auto result = project.validate(); result.failed())
        return result;
    if (!project.folder.isDirectory() || project.folder.isSymbolicLink() || !destination.getParentDirectory().isDirectory()
        || destination == juce::File {})
        return juce::Result::fail("Choose a new folder for the portable project.");

    // Keep inactive loop passes and muted clips. They remain available after the project is moved.
    std::map<juce::String, std::int64_t> audioRegions;
    std::set<juce::String> rigs;
    for (const auto& track : project.tracks)
    {
        if (track.rig.isNotEmpty())
            rigs.insert(track.rig);
        for (const auto& clip : track.clips)
            audioRegions[clip.asset] = std::max(audioRegions[clip.asset], clip.offset + clip.length);
    }

    std::map<juce::String, ProjectCopyFile> files;
    std::map<juce::String, ProjectTakeFiles> takes;
    const auto retainFile = [&](const juce::File& source, const juce::String& path)
    {
        files.try_emplace(path, ProjectCopyFile { source, path, source.getSize(), source.getLastModificationTime() });
    };
    for (const auto& [path, frames] : audioRegions)
    {
        if (canceled(control))
            return juce::Result::fail("Export canceled.");
        const auto file = project.resolveAsset(path);
        const auto reader = AudioFilePlayer::openReader(file);
        if (!reader || reader->sampleRate != project.sampleRate || reader->numChannels < 1 || reader->numChannels > 2
            || reader->lengthInSamples < frames)
            return juce::Result::fail("Missing or incompatible project audio: " + path);
        retainFile(file, path);
        if (path.startsWith("takes/"))
        {
            auto& take = takes[path.upToLastOccurrenceOf("/", false, false)];
            take.folder = file.getParentDirectory();
            take.frames = std::max(take.frames, static_cast<std::int64_t>(reader->lengthInSamples));
        }
    }
    for (const auto& rig : rigs)
    {
        const auto file = project.resolveAsset(rig);
        if (file == juce::File {})
            return juce::Result::fail("Missing project rig: " + rig);
        // A template may reference a rig from a take folder without authorizing a copy of its audio.
        if (!audioRegions.empty())
            takes[rig.upToLastOccurrenceOf("/", false, false)].folder = file.getParentDirectory();
    }

    // Complete the take groups that the arrangement uses, including DI stems without a visible clip.
    juce::StringArray stemNames { "Dry DI.wav", "Processed.wav", "Second Processed.wav", "Microphone.wav", "Input Gain DI.wav",
                                     "Backing Track.wav", "Practice Mix.wav", "Camera Microphone.wav" };
    // Include armed returns even after the corresponding clip has been removed.
    const Recorder::Take names { project.folder };
    for (unsigned port = 0; port < Recorder::routeStemCount; ++port)
        stemNames.add(names.routeFile(port).getFileName());
    for (auto& [path, take] : takes)
    {
        if (canceled(control))
            return juce::Result::fail("Export canceled.");
        for (const auto& name : stemNames)
        {
            const auto relative = path + "/" + name;
            const auto file = project.resolveAsset(relative);
            if (file == juce::File {})
                continue;
            const auto reader = AudioFilePlayer::openReader(file);
            if (!reader || reader->sampleRate != project.sampleRate || reader->numChannels < 1 || reader->numChannels > 2)
                return juce::Result::fail("Incompatible take audio: " + relative);
            retainFile(file, relative);
            take.frames = std::max(take.frames, static_cast<std::int64_t>(reader->lengthInSamples));
        }
        for (const auto* name : { "Rig.ct", "Second Rig.ct", "Rig.cyfrin" })
        {
            const auto file = take.folder.getChildFile(name);
            if (file.exists() || file.isSymbolicLink())
                rigs.insert(path + "/" + name);
        }
        for (const auto* name : { "Mixer.json", "Take Edit.json" })
        {
            const auto file = take.folder.getChildFile(name);
            if (file.existsAsFile() && !file.isSymbolicLink() && file.getSize() <= 64 * 1024)
                retainFile(file, path + "/" + name);
        }
    }

    juce::int64 total = 0;
    for (const auto& [path, file] : files)
    {
        if (file.bytes <= 0 || file.bytes > std::numeric_limits<juce::int64>::max() - total)
            return juce::Result::fail("Invalid project copy size: " + path);
        total += file.bytes;
    }
    if (canceled(control))
        return juce::Result::fail("Export canceled.");
    if (!createProjectDestination(destination))
        return juce::Result::fail("Choose an unused folder name for the portable project.");
    bool published = false;
    const auto cleanup = juce::ScopeGuard { [&]
    {
        if (!published && !destination.isSymbolicLink())
            destination.deleteRecursively();
    } };

    // Validate and package first, before streaming audio that may be very large.
    std::size_t packaged = 0;
    const auto assetSteps = rigs.size() + takes.size();
    const auto reportAssets = [&]
    {
        ++packaged;
        if (control.progress)
            control.progress(0.10f * static_cast<float>(packaged) / static_cast<float>(assetSteps));
    };
    for (const auto& path : rigs)
    {
        if (canceled(control))
            return juce::Result::fail("Export canceled.");
        const auto input = project.folder.getChildFile(path);
        if (!input.existsAsFile() || input.isSymbolicLink())
            return juce::Result::fail("Missing or redirected saved rig: " + path);
        const auto output = destination.getChildFile(path);
        if (const auto result = output.getParentDirectory().createDirectory(); result.failed())
            return result;
        if (const auto result = packageRigSnapshot(input, output, allowExternalRigAssets); result.failed())
            return result;
        reportAssets();
    }
    for (const auto& [path, take] : takes)
    {
        if (const auto result = packageAutomation(take, destination.getChildFile(path), allowExternalRigAssets, control); result.failed())
            return result;
        reportAssets();
    }

    std::vector<char> buffer(256 * 1024);
    juce::int64 copied = 0;
    for (const auto& [path, file] : files)
        if (const auto result = copyProjectFile(file, destination, control, buffer, copied, total); result.failed())
            return result;

    if (canceled(control))
        return juce::Result::fail("Export canceled.");
    auto portable = project;
    portable.folder = destination;
    // Relocating assets changes the rig snapshot. A portable copy always opens on the editable source.
    for (auto& lane : portable.tracks)
    {
        lane.frozenAudio.clear();
        lane.freezeKey.clear();
    }
    // Publishing the manifest last keeps an interrupted copy from opening as a complete project.
    if (const auto result = portable.save(); result.failed())
        return result;
    published = true;
    if (control.progress)
        control.progress(1.0f);
    return juce::Result::ok();
}
} // namespace cyfrin
