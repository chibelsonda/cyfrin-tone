#include "features/recorder/ProjectRecording.h"

#include "features/recorder/TakeAudioFiles.h"
#include "features/recorder/PortableProject.h"
#include "features/recorder/TakeLibrary.h"
#include "infrastructure/devices/AudioFileWriter.h"

#include <algorithm>

namespace cyfrin
{
namespace
{
/// Derive the same source set for discovery, repair and placement. Never let a disabled
/// DI or a stray practice file shorten the synchronized interval of a project take.
ProjectRecoveryAudio expectedAudio(const ProjectRecording& journal, const juce::File& folder)
{
    const Recorder::Take source { folder };
    ProjectRecoveryAudio audio { journal.sampleRate, static_cast<int>(journal.additionalTracks.size()), {} };
    if (journal.saveDry)
        audio.stems.add(source.dryFile().getFileNameWithoutExtension());
    if (journal.dual)
        audio.stems.add(source.wetFile().getFileNameWithoutExtension());
    for (unsigned port = 0; port < Recorder::routeStemCount; ++port)
        if (journal.routeStems & (1u << port))
            audio.stems.add(source.routeFile(port).getFileNameWithoutExtension());
    if (journal.secondaryTrack.isNotEmpty())
        audio.stems.add(source.microphoneFile().getFileNameWithoutExtension());
    if (journal.secondRigStem >= 0)
        audio.stems.add(source.secondRigFile().getFileNameWithoutExtension());
    for (int slot = 0; slot < audio.inputCount; ++slot)
        if (slot != journal.secondRigStem || journal.saveSecondDry.value_or(journal.saveDry))
            audio.stems.add(source.additionalInputFile(slot).getFileNameWithoutExtension());
    return audio;
}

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
        && (recording.punch == ProjectLoop {} || (recording.loopFrames == 0 && recording.punch.start >= recording.start
            && recording.punch.end > recording.punch.start && recording.punch.end <= limit))
        && recording.punchFadeMs >= 0 && recording.punchFadeMs <= RecordingProject::maximumPunchFadeMs
        && (recording.punchFadeMs == 0 || recording.punch.end > 0)
        && recording.offset >= -rate && recording.offset <= rate
        && (recording.saveDry || recording.dual)
        && (!recording.routeStems || (recording.dual && !(recording.routeStems >> Recorder::routeStemCount)))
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

/// Validate the placement before opening any stem. Optional interrupted rig ends cap the
/// readable WAV prefix and can never authorize reading beyond the verified file length.
std::optional<ProjectRecording> readJournal(const RecordingProject& project, const juce::File& folder,
                                            std::optional<Recorder::Take::RigFrames>* rigFrames = nullptr)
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
    if (version < 1 || version > 7 || rate != project.sampleRate || offset < -rate || offset > rate
        || latency < 0 || latency > 10 * rate || !data["dual"].isBool())
        return {};
    ProjectRecording recording { data["id"].toString(), data["project"].toString(), data["primary"].toString(),
        data["secondary"].toString(), juce::int64(data["start"]), juce::int64(data["loopFrames"]),
        static_cast<int>(rate), static_cast<int>(offset), static_cast<int>(latency), bool(data["dual"]) };
    if (data.hasProperty("routeStems"))
    {
        if (!data["routeStems"].isInt() || int(data["routeStems"]) <= 0)
            return {};
        recording.routeStems = static_cast<unsigned>(int(data["routeStems"]));
    }
    if (version == 6 || data.hasProperty("punchStart") || data.hasProperty("punchEnd"))
    {
        for (const auto* key : { "punchStart", "punchEnd" })
            if (!data[key].isInt() && !data[key].isInt64())
                return {};
        recording.punch = { juce::int64(data["punchStart"]), juce::int64(data["punchEnd"]) };
    }
    if (data.hasProperty("punchFadeMs"))
    {
        if (!data["punchFadeMs"].isInt())
            return {};
        recording.punchFadeMs = int(data["punchFadeMs"]);
    }
    if (version >= 3)
    {
        if (!data["saveDry"].isBool())
            return {};
        recording.saveDry = bool(data["saveDry"]);
    }
    if (version == 4 || version == 5 || data.hasProperty("secondRigStem"))
    {
        if (!data["secondRigStem"].isInt() || !data["secondRigLatency"].isInt())
            return {};
        recording.secondRigStem = int(data["secondRigStem"]);
        recording.secondRigLatency = int(data["secondRigLatency"]);
        if (recording.secondRigStem < 0)
            return {};
    }
    if (version == 5 || data.hasProperty("saveSecondDry"))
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
    if (!validPlacement(project, recording))
        return {};
    if (version == 7)
    {
        for (const auto* key : { "acceptedFrames", "processedFrames", "secondProcessedFrames" })
            if (!data[key].isInt() && !data[key].isInt64())
                return {};
        const auto accepted = juce::int64(data["acceptedFrames"]);
        Recorder::Take::RigFrames ends { juce::int64(data["processedFrames"]), juce::int64(data["secondProcessedFrames"]) };
        if (!recording.dual || accepted < 1 || accepted > rate * 1800 || ends.primary < 0 || ends.primary > accepted
            || ends.secondary < 0 || ends.secondary > accepted || (recording.secondRigStem < 0 && ends.secondary != 0))
            return {};
        if (rigFrames)
            *rigFrames = ends;
    }
    return recording;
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

/// Bound the placement by actual WAV lengths, counting only the journal's selected stems.
Recorder::Take readStems(const juce::File& folder, const ProjectRecoveryAudio& audio)
{
    Recorder::Take take { folder, 0, audio.sampleRate };
    const auto read = [&](const juce::File& file)
    {
        if (!audio.stems.contains(file.getFileNameWithoutExtension()) || file.isSymbolicLink())
            return false;
        const auto reader = openTakeStem(file);
        if (!reader || reader->sampleRate != audio.sampleRate)
            return false;
        const auto count = static_cast<std::int64_t>(reader->lengthInSamples);
        take.frames = take.frames == 0 ? count : std::min(take.frames, count);
        return true;
    };
    for (unsigned port = 0; port < Recorder::routeStemCount; ++port)
        if (read(take.routeFile(port)))
            take.routeStems |= 1u << port;
    take.hasDry = read(take.dryFile());
    take.hasProcessed = read(take.wetFile());
    take.hasSecondRig = read(take.secondRigFile());
    take.hasMicrophone = read(take.microphoneFile());
    for (int i = 0; i < audio.inputCount; ++i)
        take.additionalInputs[static_cast<std::size_t>(i)] = read(take.additionalInputFile(i));
    return take;
}
} // namespace

int ProjectRecording::captureFrameLimit(const RecordingProject& project, std::int64_t passes) const noexcept
{
    const auto timelineEnd = std::int64_t(project.sampleRate) * RecordingProject::maximumSeconds;
    const auto takeLimit = std::int64_t(project.sampleRate) * 60 * Recorder::maximumMinutes;
    if (start < 0 || start >= timelineEnd || sampleRate != project.sampleRate || passes < 1)
        return 0;

    const auto placed = start + offset;
    if (punch.end > 0)
    {
        // Rolls are trim handles. The shifted source must still overlap the half-open punch.
        const auto end = project.punchPostRollEnd();
        if (placed >= punch.end || end + offset <= punch.start || end <= start || end - start > takeLimit)
            return 0;
        return static_cast<int>(end - start);
    }
    if (placed >= timelineEnd)
        return 0;
    if (loopFrames > 0)
    {
        // Each pass restarts at the same position. Never shorten the loop period to fit a shift.
        if (loopFrames > timelineEnd - start || placed + loopFrames <= 0)
            return 0;
        const auto count = std::min<std::int64_t>(passes, RecordingProject::maximumLoopPasses);
        return static_cast<int>(std::min(takeLimit, loopFrames * count));
    }
    // A positive offset consumes timeline space. A negative one cannot extend the playback clock.
    return static_cast<int>(std::min(takeLimit, timelineEnd - std::max(start, placed)));
}

juce::String ProjectRecording::serialize() const
{
    auto data = std::make_unique<juce::DynamicObject>();
    data->setProperty("schema", punch.end > 0 ? 6 : saveSecondDry.has_value() ? 5 : secondRigStem >= 0 ? 4 : !saveDry ? 3 : additionalTracks.empty() ? 1 : 2);
    data->setProperty("id", id);
    data->setProperty("project", projectId);
    data->setProperty("primary", primaryTrack);
    data->setProperty("secondary", secondaryTrack);
    data->setProperty("start", juce::int64(start));
    if (punch.end > 0)
    {
        data->setProperty("punchStart", juce::int64(punch.start));
        data->setProperty("punchEnd", juce::int64(punch.end));
        if (punchFadeMs > 0)
            data->setProperty("punchFadeMs", punchFadeMs);
    }
    data->setProperty("loopFrames", juce::int64(loopFrames));
    data->setProperty("rate", sampleRate);
    data->setProperty("offset", offset);
    data->setProperty("wetLatency", wetLatency);
    data->setProperty("dual", dual);
    if (routeStems)
        data->setProperty("routeStems", static_cast<int>(routeStems));
    if (punch.end > 0 || secondRigStem >= 0 || !saveDry)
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
        || take.sampleRate != recording.sampleRate || take.frames <= 0 || take.frames > std::int64_t(project.sampleRate) * 60 * Recorder::maximumMinutes)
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
    const auto punching = recording.punch.end > 0;
    const auto start = std::max(recording.punch.start, requested);
    const auto skip = start - requested;
    const auto remaining = (punching ? recording.punch.end : std::int64_t(project.sampleRate) * RecordingProject::maximumSeconds) - start;
    const auto duration = recording.loopFrames > 0 ? recording.loopFrames : take.frames;
    // Preserve the entire accepted DI even when a stopped driver could only supply part
    // of the processed signal. Never use the zero-filled end of a WAV to mask an older clip.
    const auto primaryEnd = take.rigFrames ? std::min(take.frames, take.rigFrames->primary) : take.frames;
    const auto secondaryEnd = take.rigFrames ? std::min(take.frames, take.rigFrames->secondary) : take.frames;
    const auto wetUsable = recording.dual && take.hasProcessed && skip < duration && remaining > 0
        && primaryEnd > skip + recording.wetLatency;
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
    // A missing wet file must never turn the surviving raw DI into an audible replacement.
    const auto dryTrack = recording.dual && take.hasDry ? attachDryTrack(primary) : std::optional { primary };
    const auto secondSlot = static_cast<std::size_t>(recording.secondRigStem);
    const auto secondWetUsable = secondSlot < extraLanes.size() && take.hasSecondRig && skip < duration && remaining > 0
        && secondaryEnd > skip + recording.secondRigLatency;
    const auto secondDryTrack = secondSlot < extraLanes.size() && take.additionalInputs[secondSlot]
        ? attachDryTrack(extraLanes[secondSlot]) : std::optional<std::size_t> {};
    if (!dryTrack || (secondSlot < extraLanes.size() && take.additionalInputs[secondSlot] && !secondDryTrack))
        return juce::Result::fail("Raise the project track limit to restore the linked DI tracks.");

    // Each recorded tap gets its own muted track. Share the take ID so pass selection,
    // offsets and punch boundaries follow the DI without adding another audible return.
    std::vector<std::pair<unsigned, std::size_t>> routeTracks;
    for (unsigned port = 0; port < Recorder::routeStemCount; ++port)
    {
        if (!(recording.routeStems & take.routeStems & (1u << port)) || primaryEnd <= skip)
            continue;
        if (next.tracks.size() >= static_cast<std::size_t>(next.trackLimit))
            return juce::Result::fail("Raise the project track limit to place the recorded path and merge stems.");
        ProjectTrack lane;
        lane.mute = true;
        lane.name = next.tracks[primary].name.substring(0, 80) + " " + take.routeFile(port).getFileNameWithoutExtension();
        routeTracks.emplace_back(port, next.tracks.size());
        next.tracks.push_back(std::move(lane));
    }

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
    auto maskStatus = juce::Result::ok();
    int lastPass = 0, lastFullPass = 0, lastFullWetPass = 0;
    for (int pass = 0; pass < count; ++pass)
    {
        const auto elapsed = std::int64_t(pass) * duration;
        const auto captured = std::min(duration, take.frames - elapsed);
        const auto before = lastPass;
        const auto addClip = [&](std::size_t lane, const juce::File& file, int latency, int takeNumber, std::int64_t end)
        {
            const auto offset = elapsed + skip + latency;
            const auto frames = std::min({ captured - skip, end - offset, remaining });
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
            if (punching)
            {
                // Cap both edges to the verified part of this stem. A failed rig drain
                // can leave fewer usable wet samples than the corresponding dry input.
                const auto overlap = std::min<std::int64_t>(frames / 2, (recording.sampleRate * recording.punchFadeMs + 500) / 1000);
                if (overlap >= 2)
                    clip.fadeIn = clip.fadeOut = overlap - 1;
                if (maskStatus.wasOk())
                    maskStatus = next.maskRange(static_cast<int>(lane), { start, start + frames }, &clip);
                if (frames < recording.punch.end - recording.punch.start)
                    clip.name = "Partial " + clip.name;
            }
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
            addClip(primary, take.wetFile(), recording.wetLatency, number, primaryEnd);
            if (lastPass != before && captured == duration && primaryEnd >= elapsed + duration + recording.wetLatency
                && (!secondWetUsable || secondaryEnd >= elapsed + duration + recording.secondRigLatency))
                lastFullWetPass = lastPass;
        }
        for (const auto& [port, lane] : routeTracks)
            addClip(lane, take.routeFile(port), 0, number, primaryEnd);
        if (take.hasDry)
            addClip(*dryTrack, take.dryFile(), 0, number, take.frames);
        if (recording.secondaryTrack.isNotEmpty() && take.hasMicrophone)
            addClip(secondary, take.microphoneFile(), 0, secondaryNumber, take.frames);
        if (secondWetUsable)
            addClip(extraLanes[secondSlot], take.secondRigFile(), recording.secondRigLatency, extraTakeNumbers[secondSlot], secondaryEnd);
        for (std::size_t i = 0; i < extraLanes.size(); ++i)
            if (take.additionalInputs[i])
                addClip(i == secondSlot ? secondDryTrack.value_or(extraLanes[i]) : extraLanes[i],
                        take.additionalInputFile(static_cast<int>(i)), 0, extraTakeNumbers[i], take.frames);
        if (lastPass != before && captured == duration)
            lastFullPass = lastPass;
    }
    if (maskStatus.failed())
        return maskStatus;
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
        const auto expected = expectedAudio(*recording, folder);
        const auto hasAudio = std::ranges::any_of(expected.stems, [&](const auto& name)
        {
            return openRecoveryStem(folder.getChildFile(name + ".wav"), expected.sampleRate) != nullptr;
        });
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
    std::optional<Recorder::Take::RigFrames> rigFrames;
    const auto journal = readJournal(project, recovery.folder, &rigFrames);
    if (!journal || journal->id != recovery.recording.id)
        return juce::Result::fail("The recording journal changed or is no longer available.");
    if (hasPlacement(project, journal->id))
        return juce::Result::ok();

    auto source = recovery.folder;
    auto partial = false;
    const auto audio = expectedAudio(*journal, source);
    const Recorder::Take original { source };
    for (const auto& stem : audio.stems)
    {
        const auto finished = source.getChildFile(stem + ".wav");
        const auto checkpoint = source.getChildFile(stem + ".partial.wav");
        if (finished.isSymbolicLink() || checkpoint.isSymbolicLink())
            return juce::Result::fail("The recovery folder contains redirected audio files.");
        partial |= checkpoint.existsAsFile();
    }
    if (original.rigFile().isSymbolicLink() || original.secondRigSnapshot().isSymbolicLink() || original.mixerFile().isSymbolicLink())
        return juce::Result::fail("The recovery folder contains redirected rig or mixer files.");
    if (partial)
    {
        const auto recovered = recoverTakeAudio(source, source.getParentDirectory(), &audio);
        if (recovered.status.failed())
            return recovered.status;
        source = recovered.folder;
        warning = recovered.warning;
    }
    auto take = readStems(source, audio);
    take.rigFrames = rigFrames;
    // Repaired copies end at the shortest checkpoint. Compare with the untouched files so
    // the user can distinguish a longer surviving tail from a stream that never reached disk.
    juce::StringArray details;
    const auto describe = [&](const juce::File& file, bool available)
    {
        const auto name = file.getFileNameWithoutExtension();
        if (!available)
        {
            details.add(name + " unavailable from frame 0.");
            return;
        }
        const auto reader = openRecoveryStem(file, audio.sampleRate);
        if (reader && reader->lengthInSamples > take.frames)
            details.add(name + " retained only in the original from frame " + juce::String(take.frames)
                        + " through " + juce::String(reader->lengthInSamples - 1) + ".");
    };
    if (journal->saveDry)
        describe(original.dryFile(), take.hasDry);
    if (journal->dual)
        describe(original.wetFile(), take.hasProcessed);
    for (unsigned port = 0; port < Recorder::routeStemCount; ++port)
        if (journal->routeStems & (1u << port))
            describe(original.routeFile(port), (take.routeStems & (1u << port)) != 0);
    if (journal->secondaryTrack.isNotEmpty())
        describe(original.microphoneFile(), take.hasMicrophone);
    if (journal->secondRigStem >= 0)
        describe(original.secondRigFile(), take.hasSecondRig);
    for (int slot = 0; slot < audio.inputCount; ++slot)
        if (slot != journal->secondRigStem || journal->saveSecondDry.value_or(journal->saveDry))
            describe(original.additionalInputFile(slot), take.additionalInputs[static_cast<std::size_t>(slot)]);
    if (rigFrames)
    {
        const auto missing = [&](const char* name, std::int64_t end)
        {
            if (end < take.frames)
                details.add(juce::String(name) + " unavailable from frame " + juce::String(end)
                            + " through " + juce::String(take.frames - 1) + ". Padded audio excluded.");
        };
        if (take.hasProcessed)
            missing("Processed", rigFrames->primary);
        if (take.hasSecondRig)
            missing("Second processed", rigFrames->secondary);
    }
    if (warning.isNotEmpty())
        details.add(warning);
    if (!details.isEmpty())
        warning = original.folder.getFileName() + " restored " + juce::String(take.frames)
            + " common frames. The end of the performance is unconfirmed.\n" + details.joinIntoString("\n");
    return placeProjectRecording(project, *journal, take);
}

juce::Result recoverProjectCopy(RecordingProject& project, const ProjectRecovery& recovery, juce::String& warning)
{
    auto restored = project;
    if (const auto result = recoverProjectRecording(restored, recovery, warning); result.failed())
        return result;
    if (warning.isEmpty())
        warning = "Recovered copy opened. Only verified WAV frames were restored. Check the last note.";
    restored.startNewIdentity();
    restored.name = restored.name.substring(0, 86) + " Recovered";
    const auto folder = project.folder.getParentDirectory().getNonexistentChildFile(
        juce::File::createLegalFileName(restored.name), {}, false);
    if (const auto result = exportPortableProject(restored, folder, true); result.failed())
        return result;
    return RecordingProject::load(folder.getChildFile("project.json"), project);
}
} // namespace cyfrin
