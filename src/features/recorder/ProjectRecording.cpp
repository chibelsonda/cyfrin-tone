#include "features/recorder/ProjectRecording.h"

#include "features/recorder/TakeAudioFiles.h"
#include "features/recorder/TakeLibrary.h"
#include "infrastructure/devices/AudioFileWriter.h"

#include <algorithm>
#include <array>

namespace cyfrin
{
namespace
{
constexpr std::array stemNames { "Dry DI", "Processed", "Second Processed", "Microphone" };
constexpr std::array recoverableStems { "Dry DI", "Processed", "Second Processed", "Practice Mix", "Backing Track", "Microphone", "Input Gain DI" };

bool validId(const juce::String& text)
{
    return text.length() == 32 && text.containsOnly("0123456789abcdef");
}

bool validPlacement(const RecordingProject& project, const ProjectRecording& recording)
{
    const auto rate = project.sampleRate;
    const auto limit = std::int64_t(rate) * RecordingProject::maximumSeconds;
    if (recording.additionalTracks.size() >= maximumRecorderInputs)
        return false;
    juce::StringArray assigned { recording.primaryTrack, recording.secondaryTrack };
    for (const auto& track : recording.additionalTracks)
    {
        if (!validId(track) || assigned.contains(track))
            return false;
        assigned.add(track);
    }
    return validId(recording.id) && recording.projectId == project.id && recording.sampleRate == rate
        && validId(recording.primaryTrack) && (recording.secondaryTrack.isEmpty() || validId(recording.secondaryTrack))
        && recording.primaryTrack != recording.secondaryTrack && recording.start >= 0 && recording.start < limit
        && recording.offset >= -rate && recording.offset <= rate
        && (recording.saveDry || recording.dual)
        && (recording.secondRigStem == -1 || (recording.dual && recording.secondRigStem >= 0
            && static_cast<std::size_t>(recording.secondRigStem) < recording.additionalTracks.size()))
        && (!recording.saveSecondDry.has_value() || recording.secondRigStem >= 0)
        && recording.secondRigLatency >= 0 && recording.secondRigLatency <= 10 * rate
        && recording.wetLatency >= 0 && recording.wetLatency <= 10 * rate
        && (recording.loopFrames == 0 || (recording.loopFrames >= rate / 20 && recording.loopFrames <= limit - recording.start));
}

bool hasPlacement(const RecordingProject& project, const juce::String& id)
{
    return project.discardedTakes.contains(id) || project.activePasses.contains(id) || std::any_of(project.tracks.begin(), project.tracks.end(),
        [&](const auto& track) { return std::any_of(track.clips.begin(), track.clips.end(), [&](const auto& clip) { return clip.take == id; }); });
}

/// Parse journals owned by this project and reject invalid sample ranges before using them in placement.
std::optional<ProjectRecording> readJournal(const RecordingProject& project, const juce::File& folder)
{
    const auto file = Recorder::Take { folder }.projectJournalFile();
    if (file.isSymbolicLink() || file.getSize() < 1 || file.getSize() > 4096)
        return {};
    juce::var data;
    if (juce::JSON::parse(file.loadFileAsString(), data).failed() || data.getDynamicObject() == nullptr)
        return {};
    for (const auto* key : { "id", "project", "primary", "secondary" })
        if (!data[key].isString())
            return {};
    for (const auto* key : { "schema", "start", "loopFrames", "rate", "offset", "wetLatency" })
        if (!data[key].isInt() && !data[key].isInt64())
            return {};
    const auto rate = juce::int64(data["rate"]);
    const auto offset = juce::int64(data["offset"]);
    const auto latency = juce::int64(data["wetLatency"]);
    const auto version = juce::int64(data["schema"]);
    if (version < 1 || version > 5 || rate != project.sampleRate || offset < -rate || offset > rate
        || latency < 0 || latency > 10 * rate || !data["dual"].isBool())
        return {};
    ProjectRecording recording { data["id"].toString(), data["project"].toString(), data["primary"].toString(),
        data["secondary"].toString(), juce::int64(data["start"]), juce::int64(data["loopFrames"]),
        static_cast<int>(rate), static_cast<int>(offset), static_cast<int>(latency), bool(data["dual"]) };
    if (version >= 3)
    {
        if (!data["saveDry"].isBool())
            return {};
        recording.saveDry = bool(data["saveDry"]);
    }
    if (version >= 4)
    {
        if (!data["secondRigStem"].isInt() || !data["secondRigLatency"].isInt())
            return {};
        recording.secondRigStem = int(data["secondRigStem"]);
        recording.secondRigLatency = int(data["secondRigLatency"]);
        if (recording.secondRigStem < 0)
            return {};
    }
    if (version >= 5)
    {
        if (!data["saveSecondDry"].isBool())
            return {};
        recording.saveSecondDry = static_cast<bool>(data["saveSecondDry"]);
    }
    if (version == 2 || data.hasProperty("inputs"))
    {
        const auto* tracks = data["inputs"].getArray();
        if (!tracks || tracks->isEmpty() || tracks->size() >= maximumRecorderInputs)
            return {};
        for (const auto& track : *tracks)
        {
            if (!track.isString())
                return {};
            recording.additionalTracks.push_back(track.toString());
        }
    }
    return validPlacement(project, recording) ? std::optional { recording } : std::nullopt;
}

bool projectTakeFolder(const RecordingProject& project, const juce::File& folder)
{
    const auto root = project.folder.getChildFile("takes");
    return folder.getParentDirectory() == root && folder.isDirectory() && !root.isSymbolicLink() && !folder.isSymbolicLink();
}

juce::String stemPath(const juce::File& file)
{
    return "takes/" + file.getParentDirectory().getFileName() + "/" + file.getFileName();
}

/// Read finalized WAV lengths directly so a stale or missing take manifest cannot hide an intact stem.
Recorder::Take readStems(const juce::File& folder, int sampleRate, int additionalCount)
{
    Recorder::Take take { folder, 0, sampleRate };
    const auto read = [&](const juce::File& file)
    {
        const auto reader = file.isSymbolicLink() ? nullptr : openTakeStem(file);
        if (!reader || reader->sampleRate != sampleRate)
            return false;
        const auto count = static_cast<std::int64_t>(reader->lengthInSamples);
        take.frames = take.frames == 0 ? count : std::min(take.frames, count);
        return true;
    };
    take.hasDry = read(take.dryFile());
    take.hasProcessed = read(take.wetFile());
    take.hasSecondRig = read(take.secondRigFile());
    take.hasMicrophone = read(take.microphoneFile());
    for (int i = 0; i < additionalCount; ++i)
        take.additionalInputs[static_cast<std::size_t>(i)] = read(take.additionalInputFile(i));
    return take;
}
} // namespace

juce::String ProjectRecording::serialize() const
{
    auto data = std::make_unique<juce::DynamicObject>();
    data->setProperty("schema", saveSecondDry.has_value() ? 5 : secondRigStem >= 0 ? 4 : !saveDry ? 3 : additionalTracks.empty() ? 1 : 2);
    data->setProperty("id", id);
    data->setProperty("project", projectId);
    data->setProperty("primary", primaryTrack);
    data->setProperty("secondary", secondaryTrack);
    data->setProperty("start", juce::int64(start));
    data->setProperty("loopFrames", juce::int64(loopFrames));
    data->setProperty("rate", sampleRate);
    data->setProperty("offset", offset);
    data->setProperty("wetLatency", wetLatency);
    data->setProperty("dual", dual);
    if (secondRigStem >= 0 || !saveDry)
        data->setProperty("saveDry", saveDry);
    if (secondRigStem >= 0)
    {
        data->setProperty("secondRigStem", secondRigStem);
        data->setProperty("secondRigLatency", secondRigLatency);
        if (saveSecondDry.has_value())
            data->setProperty("saveSecondDry", *saveSecondDry);
    }
    if (!additionalTracks.empty())
    {
        juce::Array<juce::var> tracks;
        for (const auto& track : additionalTracks)
            tracks.add(track);
        data->setProperty("inputs", std::move(tracks));
    }
    return juce::JSON::toString(juce::var(data.release()), true);
}

juce::Result placeProjectRecording(RecordingProject& project, const ProjectRecording& recording, const Recorder::Take& take)
{
    if (!validPlacement(project, recording) || !projectTakeFolder(project, take.folder)
        || take.sampleRate != recording.sampleRate || take.frames <= 0 || take.frames > std::int64_t(project.sampleRate) * 1800)
        return juce::Result::fail("The recorded audio or placement metadata is incompatible with this project.");
    if (hasPlacement(project, recording.id))
        return juce::Result::ok();

    auto next = project;
    const auto findTrack = [&](const juce::String& id)
    {
        const auto found = std::find_if(next.tracks.begin(), next.tracks.end(), [&id](const auto& track) { return track.id == id; });
        return static_cast<std::size_t>(std::distance(next.tracks.begin(), found));
    };
    const auto primary = findTrack(recording.primaryTrack);
    const auto secondary = findTrack(recording.secondaryTrack);
    if (primary == next.tracks.size() || (secondary == next.tracks.size() && recording.secondaryTrack.isNotEmpty()))
        return juce::Result::fail("A recording track is missing. Open a project revision with the original tracks to recover the take.");
    std::vector<std::size_t> extraLanes;
    for (const auto& track : recording.additionalTracks)
    {
        const auto lane = findTrack(track);
        if (lane == next.tracks.size())
            return juce::Result::fail("An input track is missing. Open a revision with the original tracks to recover the take.");
        extraLanes.push_back(lane);
    }

    const auto requested = recording.start + recording.offset;
    const auto start = std::max<std::int64_t>(0, requested);
    const auto skip = std::max<std::int64_t>(0, -requested);
    const auto remaining = std::int64_t(project.sampleRate) * RecordingProject::maximumSeconds - start;
    const auto duration = recording.loopFrames > 0 ? recording.loopFrames : take.frames;
    const auto wetUsable = recording.dual && take.hasProcessed && skip < duration && remaining > 0
        && take.frames > skip + recording.wetLatency;
    const auto attachDryTrack = [&](std::size_t wet) -> std::optional<std::size_t>
    {
        const auto linked = findTrack(next.tracks[wet].linkedTrack);
        if (linked < next.tracks.size())
            return linked;
        if (next.tracks.size() >= static_cast<std::size_t>(next.trackLimit))
            return {};
        ProjectTrack dry;
        dry.name = next.tracks[wet].name.substring(0, 95) + " DI";
        dry.role = ProjectTrackRole::dry;
        dry.mute = true;
        dry.linkedTrack = next.tracks[wet].id;
        next.tracks[wet].linkedTrack = dry.id;
        next.tracks.push_back(std::move(dry));
        return linked;
    };
    const auto dryTrack = wetUsable && take.hasDry ? attachDryTrack(primary) : std::optional { primary };
    const auto secondSlot = static_cast<std::size_t>(recording.secondRigStem);
    const auto secondWetUsable = secondSlot < extraLanes.size() && take.hasSecondRig && skip < duration && remaining > 0
        && take.frames > skip + recording.secondRigLatency;
    const auto secondDryTrack = secondWetUsable && take.additionalInputs[secondSlot]
        ? attachDryTrack(extraLanes[secondSlot]) : std::optional<std::size_t> {};
    if (!dryTrack || (secondWetUsable && take.additionalInputs[secondSlot] && !secondDryTrack))
        return juce::Result::fail("Raise the project track limit to restore the linked DI tracks.");

    const auto nextTakeNumber = [](const ProjectTrack& track)
    {
        juce::StringArray existing;
        for (const auto& clip : track.clips)
            if (clip.take.isNotEmpty())
                existing.addIfNotAlreadyThere(clip.take);
        return std::max(track.takeCount, existing.size()) + 1;
    };
    const auto number = nextTakeNumber(next.tracks[primary]);
    const auto secondaryNumber = secondary < next.tracks.size() ? nextTakeNumber(next.tracks[secondary]) : 0;
    std::vector<int> extraTakeNumbers;
    for (const auto lane : extraLanes)
        extraTakeNumbers.push_back(nextTakeNumber(next.tracks[lane]));
    const auto count = static_cast<int>(std::min<std::int64_t>((take.frames + duration - 1) / duration, RecordingProject::maximumLoopPasses));
    int lastPass = 0, lastFullPass = 0, lastFullWetPass = 0;
    for (int pass = 0; pass < count; ++pass)
    {
        const auto elapsed = std::int64_t(pass) * duration;
        const auto captured = std::min(duration, take.frames - elapsed);
        const auto before = lastPass;
        const auto addClip = [&](std::size_t lane, const juce::File& file, int latency, int takeNumber)
        {
            const auto offset = elapsed + skip + latency;
            const auto frames = std::min({ captured - skip, take.frames - offset, remaining });
            if (frames <= 0)
                return;
            ProjectClip clip;
            clip.asset = stemPath(file);
            clip.take = recording.id;
            clip.takeNumber = takeNumber;
            auto& track = next.tracks[lane];
            track.takeCount = std::max(track.takeCount, clip.takeNumber);
            clip.name = "Take " + juce::String(clip.takeNumber) + " | " + file.getFileNameWithoutExtension();
            clip.start = start;
            clip.offset = offset;
            clip.length = frames;
            if (recording.loopFrames > 0)
            {
                clip.pass = pass + 1;
                clip.name = "Take " + juce::String(clip.takeNumber) + " | Pass " + juce::String(clip.pass);
            }
            track.clips.push_back(std::move(clip));
            lastPass = pass + 1;
        };
        if (wetUsable)
        {
            addClip(primary, take.wetFile(), recording.wetLatency, number);
            if (lastPass != before && captured == duration)
                lastFullWetPass = lastPass;
        }
        if (take.hasDry)
            addClip(*dryTrack, take.dryFile(), 0, number);
        if (recording.secondaryTrack.isNotEmpty() && take.hasMicrophone)
            addClip(secondary, take.microphoneFile(), 0, secondaryNumber);
        if (secondWetUsable)
            addClip(extraLanes[secondSlot], take.secondRigFile(), recording.secondRigLatency, extraTakeNumbers[secondSlot]);
        for (std::size_t i = 0; i < extraLanes.size(); ++i)
            if (take.additionalInputs[i])
                addClip(i == secondSlot ? secondDryTrack.value_or(extraLanes[i]) : extraLanes[i],
                        take.additionalInputFile(static_cast<int>(i)), 0, extraTakeNumbers[i]);
        if (lastPass != before && captured == duration)
            lastFullPass = lastPass;
    }
    if (lastPass == 0)
        return juce::Result::fail("The recording has no audio inside the saved placement range.");
    if (recording.loopFrames > 0)
    {
        // If a rig's latency runs past the end of a short pass, favor the latest complete pass that has processed audio.
        const auto preferred = wetUsable ? lastFullWetPass : lastFullPass;
        next.activePasses[recording.id] = preferred > 0 ? preferred : lastPass;
    }
    if (const auto rig = take.rigFile(); recording.dual && !next.tracks[primary].rigPinned
        && rig.getFileName() == "Rig.ct" && !rig.isSymbolicLink() && rig.existsAsFile())
        next.tracks[primary].rig = stemPath(rig);
    if (const auto rig = take.secondRigSnapshot(); secondWetUsable && !next.tracks[extraLanes[secondSlot]].rigPinned
        && !rig.isSymbolicLink() && rig.existsAsFile())
        next.tracks[extraLanes[secondSlot]].rig = stemPath(rig);
    if (const auto result = next.validate(); result.failed())
        return result;
    project = std::move(next);
    return juce::Result::ok();
}

std::vector<ProjectRecovery> findProjectRecoveries(const RecordingProject& project)
{
    std::vector<ProjectRecovery> found;
    const auto root = project.folder.getChildFile("takes");
    if (!root.isDirectory() || root.isSymbolicLink())
        return found;
    for (const auto& entry : juce::RangedDirectoryIterator(root, false, "*", juce::File::findDirectories, juce::File::FollowSymlinks::no))
    {
        if (audioFileJobCancelled())
            break;
        const auto folder = entry.getFile();
        if (!projectTakeFolder(project, folder))
            continue;
        auto recording = readJournal(project, folder);
        if (!recording || hasPlacement(project, recording->id))
            continue;
        auto hasAudio = std::any_of(stemNames.begin(), stemNames.end(), [&](const auto* name)
        {
            for (const auto* extension : { ".wav", ".partial.wav" })
            {
                const auto file = folder.getChildFile(juce::String(name) + extension);
                if (const auto wav = file.isSymbolicLink() ? nullptr : openTakeStem(file); wav && wav->sampleRate == project.sampleRate)
                    return true;
            }
            return false;
        });
        const Recorder::Take interrupted { folder };
        for (std::size_t i = 0; !hasAudio && i < recording->additionalTracks.size(); ++i)
            for (const bool checkpoint : { false, true })
            {
                const auto file = interrupted.additionalInputFile(static_cast<int>(i), checkpoint);
                if (const auto wav = file.isSymbolicLink() ? nullptr : openTakeStem(file); wav && wav->sampleRate == project.sampleRate)
                    hasAudio = true;
            }
        if (hasAudio)
            found.push_back({ folder, std::move(*recording) });
    }
    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.folder.getFileName() > b.folder.getFileName(); });
    return found;
}

juce::Result recoverProjectRecording(RecordingProject& project, const ProjectRecovery& recovery, juce::String& warning)
{
    warning.clear();
    if (!projectTakeFolder(project, recovery.folder))
        return juce::Result::fail("The recovery folder is outside this project.");
    const auto journal = readJournal(project, recovery.folder);
    if (!journal || journal->id != recovery.recording.id)
        return juce::Result::fail("The recording journal changed or is no longer available.");
    if (hasPlacement(project, journal->id))
        return juce::Result::ok();

    auto source = recovery.folder;
    auto partial = false;
    for (const auto* stem : recoverableStems)
    {
        const auto finished = source.getChildFile(juce::String(stem) + ".wav");
        const auto checkpoint = source.getChildFile(juce::String(stem) + ".partial.wav");
        if (finished.isSymbolicLink() || checkpoint.isSymbolicLink())
            return juce::Result::fail("The recovery folder contains redirected audio files.");
        partial |= checkpoint.existsAsFile();
    }
    const Recorder::Take original { source };
    const auto extraCount = static_cast<int>(journal->additionalTracks.size());
    for (int i = 0; i < extraCount; ++i)
    {
        const auto finished = original.additionalInputFile(i);
        const auto checkpoint = original.additionalInputFile(i, true);
        if (finished.isSymbolicLink() || checkpoint.isSymbolicLink())
            return juce::Result::fail("The recovery folder contains redirected input stems.");
        partial |= checkpoint.existsAsFile();
    }
    if (original.rigFile().isSymbolicLink() || original.secondRigSnapshot().isSymbolicLink() || original.mixerFile().isSymbolicLink())
        return juce::Result::fail("The recovery folder contains redirected rig or mixer files.");
    if (partial)
    {
        const auto recovered = recoverTakeAudio(source, source.getParentDirectory(), extraCount);
        if (recovered.status.failed())
            return recovered.status;
        source = recovered.folder;
        warning = recovered.warning;
    }
    auto take = readStems(source, project.sampleRate, extraCount);
    bool missingInput = false;
    for (int slot = 0; slot < extraCount; ++slot)
        missingInput |= (slot != journal->secondRigStem || journal->saveSecondDry.value_or(journal->saveDry)) && !take.additionalInputs[static_cast<std::size_t>(slot)];
    if ((journal->saveDry && !take.hasDry) || (journal->dual && !take.hasProcessed) || (journal->secondaryTrack.isNotEmpty() && !take.hasMicrophone)
        || (journal->secondRigStem >= 0 && !take.hasSecondRig) || missingInput)
        warning = "Some requested stems were unavailable. Usable audio was restored.";
    return placeProjectRecording(project, *journal, take);
}
} // namespace cyfrin
