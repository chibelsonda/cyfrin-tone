#include "apps/plugin/Processor.h"
#include "core/audio/Tempo.h"
#include "features/looper/PerformanceLooper.h"
#include "features/midi/MidiSwitches.h"
#include "features/practice/Metronome.h"
#include "features/practice/PracticeSession.h"
#include "features/recorder/ProjectPlayback.h"
#include "features/recorder/PortableProject.h"
#include "features/recorder/PortableRigAssets.h"
#include "features/recorder/TakeAutomation.h"
#include "features/recorder/TakeReamp.h"
#include "features/recorder/ProjectRecording.h"
#include "features/recorder/Recorder.h"
#include "features/recorder/RecordingProject.h"
#include "features/recorder/ProjectExportBatch.h"
#include "infrastructure/devices/AudioFilePlayer.h"
#include "infrastructure/devices/AudioFileWriter.h"
#include "ui/components/recorder/RecordingProjectView.h"

#if JUCE_LINUX
 #include <csignal>
 #include <sys/resource.h>
#endif

#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <future>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <thread>

#if defined(CYFRIN_CALLBACK_HEAP_PROBE)
unsigned callbackHeapCalls() noexcept;
#endif

namespace
{
using namespace cyfrin;
using namespace std::chrono_literals;

constexpr int rate = 48000;

void expect(bool condition, const juce::String& message)
{
    if (!condition)
        throw std::runtime_error(message.toStdString());
}

#if defined(CYFRIN_CALLBACK_HEAP_PROBE)
/// Check the linker's C and C++ interception before accepting a zero count. Volatile
/// pointers keep the optimizer from eliding the two balanced allocation pairs.
void verifyHeapProbe()
{
    auto* volatile allocate = &std::malloc;
    auto* volatile release = &std::free;
    void* (*volatile create)(std::size_t) = &::operator new;
    void (*volatile destroy)(void*) = &::operator delete;
    const auto before = callbackHeapCalls();
    release(allocate(64));
    destroy(create(64));
    const auto observed = callbackHeapCalls() - before;
    expect(observed >= 4, "Callback heap interception is inactive");
}
#endif

/// Drive one complete standalone callback. Report unexpected heap activity only after it returns.
void checkedBlock(Processor& processor, juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
   #if defined(CYFRIN_CALLBACK_HEAP_PROBE)
    const auto before = callbackHeapCalls();
   #endif
    processor.processBlock(audio, midi);
   #if defined(CYFRIN_CALLBACK_HEAP_PROBE)
    const auto observed = callbackHeapCalls() - before;
    if (observed != 0)
        throw std::runtime_error("Heap calls during capture callback: " + std::to_string(observed));
   #endif
}

/// Poll an asynchronous result until the fixture deadline.
void waitFor(const std::function<bool()>& ready, const char* message, std::chrono::seconds timeout = 4s)
{
    const auto limit = std::chrono::steady_clock::now() + timeout;
    while (!ready() && std::chrono::steady_clock::now() < limit)
        std::this_thread::sleep_for(1ms);
    expect(ready(), message);
}

/// Poll outside the measured callbacks. Report elapsed milliseconds at each observed
/// transition, including the queue at the deadline before stack unwinding joins the writer.
/// A short stage can finish between polls. This is a transport trace, not syscall timing.
double waitForSave(const Recorder& recorder, std::chrono::seconds timeout)
{
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    const auto elapsed = [&] { return std::chrono::duration<double, std::milli>(Clock::now() - start).count(); };
    std::optional<Recorder::SaveStage> previous;
    juce::String trace;
    while (Recorder::busy(recorder.state()))
    {
        const auto stage = recorder.saveStage();
        if (previous != stage)
        {
            trace << juce::String(elapsed(), 2) << " ms " << Recorder::saveStageText(stage)
                  << " (" << recorder.queuedWriteFrames() << " frames queued) ";
            previous = stage;
        }
        if (Clock::now() - start >= timeout)
        {
            if (!Recorder::busy(recorder.state()))
                break;
            std::cerr << "Save deadline missed after " << elapsed() << " ms with " << recorder.queuedWriteFrames()
                      << " frames queued. " << trace << std::endl;
            throw std::runtime_error("Writer failed to finalize the take before the deadline");
        }
        std::this_thread::sleep_for(1ms);
    }
    const auto duration = elapsed();
    std::cout << "Save polls " << trace << duration << " ms finished" << std::endl;
    return duration;
}

/// Make a deterministic PCM source with unequal peaks on the stereo channels.
void fixture(const juce::File& result, int sampleRate, int channels, int frames)
{
    juce::WavAudioFormat wav;
    juce::AudioBuffer<float> data(channels, frames);
    for (int frame = 0; frame < frames; ++frame)
    {
        const auto phase = 2.0 * juce::MathConstants<double>::pi * 220 * frame / sampleRate;
        data.setSample(0, frame, static_cast<float>(0.16 + 0.09 * std::sin(phase)));
        if (channels == 2)
            data.setSample(1, frame, static_cast<float>(-0.12 + 0.05 * std::sin(phase * 1.5)));
    }
    const auto options = juce::AudioFormatWriterOptions{}.withSampleRate(sampleRate).withNumChannels(channels).withBitsPerSample(24);
    const auto status = writeAudioFile(result, wav, options, [&](auto& writer)
    {
        return writer.writeFromAudioSampleBuffer(data, 0, frames) ? juce::Result::ok() : juce::Result::fail("Fixture write failed");
    });
    expect(status.wasOk(), status.getErrorMessage());
}

std::unique_ptr<juce::AudioFormatReader> mix(const RecordingProject& project)
{
    auto status = juce::Result::ok();
    auto source = openProjectMix(project, status);
    expect(source != nullptr, status.getErrorMessage());
    return source;
}

/// Open the same pre-fader layout and transport path used by the standalone Recorder.
void cueTracks(ProjectPlayback& playback, const RecordingProject& project, std::int64_t frame,
               std::optional<ProjectLoop> loop = {}, std::int64_t minimumFrames = 0)
{
    auto status = juce::Result::ok();
    auto source = openProjectTracks(project, status, minimumFrames);
    expect(source != nullptr, status.getErrorMessage());
    playback.cueTracks(std::move(source), project.mixSettings(), frame, loop);
    waitFor([&] { return playback.ready(); }, "Project tracks failed to buffer");
}

/// Verify placement, per-channel mixer behavior, edits, and versioned manifest round trips.
RecordingProject arrangement(const juce::File& base)
{
    const auto leftFile = base.getChildFile("Mono 44.1 kHz.wav");
    const auto stereoFile = base.getChildFile("Stereo 48 kHz.wav");
    fixture(leftFile, 44100, 1, 44100);
    fixture(stereoFile, rate, 2, rate);

    RecordingProject project;
    project.folder = base.getChildFile("Example Song");
    project.name = "Example Song";
    expect(project.folder.createDirectory().wasOk(), "Could not create project directory");
    ProjectTrack left, stereo;
    left.name = "Rhythm";
    left.pan = -1.0f;
    stereo.name = "Backing";
    stereo.role = ProjectTrackRole::backing;
    stereo.pan = 1.0f;
    ProjectClip a, b;
    const auto importedLeft = importProjectAudio(project, leftFile, a);
    const auto importedStereo = importProjectAudio(project, stereoFile, b);
    expect(importedLeft.wasOk() && importedStereo.wasOk(), importedLeft.getErrorMessage() + importedStereo.getErrorMessage());
    expect(a.length == rate && b.length == rate, "Resampling changed the source duration");
    a.start = 6;
    a.offset = 15;
    a.length -= a.offset;
    a.fadeIn = 4;
    b.start = 15;
    left.clips.push_back(a);
    stereo.clips.push_back(b);
    project.tracks = { left, stereo };
    project.recordingOffset = -32;
    project.markers.push_back({ juce::Uuid().toString(), "Entry", 15 });
    project.loop = { 10, 3000 };
    project.tempo = 100.0;
    project.countInBars = 2;
    project.punchPreRoll.bars = 2;
    expect(project.end() == rate + 15 && project.save().wasOk(), "Could not save the arrangement");

    RecordingProject loaded;
    expect(RecordingProject::load(project.folder.getChildFile("project.json"), loaded).wasOk(), "Project could not reopen");
    expect(loaded.id == project.id && loaded.recordingOffset == -32 && loaded.tracks[1].clips[0].id == b.id
           && loaded.tracks[0].clips[0].offset == 15 && loaded.markers.front().position == 15
           && loaded.loop.end == 3000 && loaded.tempo == 100.0 && loaded.countInBars == 2
           && loaded.punchPreRoll.bars == 2 && loaded.punchPreRollStart() == 0, "Round trip changed identity or timing");
    const auto legacy = base.getChildFile("Previous arrangement format.json");
    auto legacyData = juce::JSON::parse(project.folder.getChildFile("project.json").loadFileAsString());
    legacyData.getDynamicObject()->removeProperty("punchPreRollBars");
    RecordingProject older;
    expect(legacy.replaceWithText(juce::JSON::toString(legacyData)) && RecordingProject::load(legacy, older).wasOk()
           && older.punchPreRoll.bars == 0 && older.punchPreRollStart() == older.loop.start,
           "An older project acquired a punch lead-in");
    legacyData.getDynamicObject()->setProperty("punchPreRollBars", 5);
    expect(legacy.replaceWithText(juce::JSON::toString(legacyData)) && RecordingProject::load(legacy, older).failed(),
           "Project accepted an out-of-range punch pre-roll");
    auto later = loaded;
    later.punchPreRoll = { 0, 3, 0 };
    later.punchPostRoll = { 0, 0, 2 };
    later.loop = { 200000, 250000 };
    expect(later.save().wasOk() && RecordingProject::load(later.folder.getChildFile("project.json"), later).wasOk()
        && later.punchPreRollStart() == 113600 && later.punchPostRollEnd() == 346000, "Beat or second roll changed on reload");
    expect(loaded.save().wasOk(), "Cannot restore the original punch timing");
    later = loaded;
    later.tempo = 123.45;
    later.loop = { 500000, 520000 };
    expect(later.punchPreRollStart() == 313366, "Punch pre-roll rounded a fractional-tempo duration to the wrong sample");
    later.tempo = 120.0;
    later.meter = { 6, 8, 2 };
    later.countInBars = 4;
    later.timeline.grid = ProjectTimelineSettings::Grid::bar;
    later.timeline.laneHeight = 88;
    later.folder = base.getChildFile("Six-eight session");
    expect(later.folder.createDirectory().wasOk() && later.save().wasOk()
           && RecordingProject::load(later.folder.getChildFile("project.json"), older).wasOk()
           && older.meter == later.meter && older.countInBars == 4 && older.gridStepFrames() == 72000
           && older.punchPreRollStart() == 356000 && older.timeline.laneHeight == 88,
           "The new meter, count-in, punch lead-in or track height did not round trip");
    juce::AudioBuffer<float> output(2, 64);
    auto reader = mix(loaded);
    expect(reader->read(&output, 0, 64, 0, true, true), "Project could not render");
    expect(output.getSample(0, 5) == 0.0f && output.getSample(0, 6) == 0.0f && std::abs(output.getSample(0, 12)) > 0.1f,
           "Clip start or fade did not align to the requested sample");
    expect(std::abs(output.getSample(1, 14)) < 0.00001f && std::abs(output.getSample(1, 15) + 0.12f) < 0.00001f,
           "Stereo balance or start sample is wrong");

    const auto original = project.resolveAsset(a.asset);
    const auto sourceTime = original.getLastModificationTime();
    expect(loaded.split(0, 0, 19), "Valid split failed");
    auto split = mix(loaded);
    juce::AudioBuffer<float> after(2, 64);
    expect(split->read(&after, 0, 64, 0, true, true), "Could not render split clips");
    for (int channel = 0; channel < 2; ++channel)
        for (int sample = 0; sample < 64; ++sample)
            expect(output.getSample(channel, sample) == after.getSample(channel, sample), "Split introduced a discontinuity");
    expect(original.getLastModificationTime() == sourceTime, "An edit modified source audio");

    loaded.tracks[1].solo = true;
    auto solo = mix(loaded);
    expect(solo->read(&after, 0, 64, 0, true, true) && after.getMagnitude(0, 0, 64) == 0.0f
           && after.getMagnitude(1, 0, 64) > 0.1f, "Solo ignored by mix");
    loaded.tracks[1].mute = true;
    auto muted = mix(loaded);
    expect(muted->read(&after, 0, 64, 0, true, true) && after.getMagnitude(0, 64) == 0.0f, "Mute did not override solo");

    const auto bounce = project.folder.getChildFile("Example Mix.wav");
    if (bounce.exists())
        expect(bounce.deleteFile(), "Could not replace the previous test bounce");
    expect(exportProjectMix(project, bounce, 32).wasOk(), "Float project export failed");
    auto exported = AudioFilePlayer::openReader(bounce);
    expect(exported && exported->sampleRate == rate && exported->numChannels == 2
           && exported->usesFloatingPointData && exported->lengthInSamples == project.end(), "Export format or length changed");
    expect(exportProjectMix(project, bounce, 24).failed(), "Export overwrote an existing file");
    const auto flac = project.folder.getChildFile("Example Mix.flac");
    expect(exportProjectMix(project, flac, 24).wasOk(), "FLAC project export failed");
    auto lossless = AudioFilePlayer::openReader(flac);
    expect(lossless && lossless->lengthInSamples == project.end(), "FLAC length differed from the arrangement");
    const auto stems = exportProjectStems(project, project.folder);
    expect(stems.wasOk(), stems.getErrorMessage());
    auto aligned = AudioFilePlayer::openReader(project.folder.getChildFile("Example Song Stems/01 Rhythm.wav"));
    expect(aligned && aligned->lengthInSamples == project.end() && aligned->read(&after, 0, 64, 0, true, true)
           && after.getSample(0, 5) == 0.0f && after.getMagnitude(1, 0, 64) == 0.0f,
           "Stem length, stereo routing, or shared leading silence is wrong");
    auto revision = project;
    revision.name = "Example Song revision";
    expect(revision.save().wasOk(), "Could not autosave project revision");
    RecordingProject previous;
    expect(RecordingProject::load(project.folder.getChildFile("backups/project.previous.json"), previous).wasOk()
           && previous.folder == project.folder && previous.name == project.name, "Could not restore previous project manifest");
    expect(project.save().wasOk(), "Could not restore the example project name");

    loaded.tracks.front().clips.front().asset = "audio/../outside.wav";
    expect(loaded.validate().failed(), "Project allowed a directory traversal reference");
    loaded.tracks.front().clips.front().asset = "audio/missing.wav";
    auto status = juce::Result::ok();
    expect(!openProjectMix(loaded, status) && status.failed(), "Playback silently accepted a missing file");
    const auto malformed = base.getChildFile("Invalid.json");
    expect(malformed.replaceWithText("{\"schema\":999}") && RecordingProject::load(malformed, loaded).failed()
           && loaded.id == project.id, "Invalid metadata replaced the current project");
    return project;
}

/// Count actual stored channels, including asymmetric DI choices, and reserve space
/// before converting to whole minutes. Stereo WAVs consume two channels per frame.
void recordingCapacity()
{
    RecordingProject song;
    for (const auto role : { ProjectTrackRole::guitar, ProjectTrackRole::bass, ProjectTrackRole::stereoInputs,
                             ProjectTrackRole::inputOne, ProjectTrackRole::backing })
    {
        auto& lane = song.tracks.emplace_back();
        lane.role = role;
        lane.inputFirst = static_cast<int>(song.tracks.size()) - 1;
    }
    constexpr std::array armed { 0, 1, 2 };
    expect(song.captureChannels(armed, 2) == 8 && song.captureChannels(armed, 1) == 7, "Incorrect linked WAV layout");
    song.tracks[0].captureRigDI = false;
    expect(song.captureChannels(armed, 2) == 7, "Primary DI override ignored");
    song.captureRigDI = false;
    expect(song.captureChannels(armed, 2) == 6, "Disabled DI counted against capacity");
    expect(song.captureChannels(std::array { 2, 3 }, 2) == 0 && song.captureChannels(std::array { 4 }, 2) == 0
           && song.captureChannels(std::array { -1 }, 2) == 0, "Invalid arming has a capacity estimate");
    constexpr juce::int64 reserve = 16 * 1024 * 1024;
    constexpr auto minute = juce::int64(48000) * 3 * 8 * 60;
    expect(Recorder::estimateDiskMinutes(reserve + minute - 1, rate, 24, 8) == 0
           && Recorder::estimateDiskMinutes(reserve + 4 * minute, rate, 24, 8) == 4
           && Recorder::estimateDiskMinutes(reserve + 4 * minute, rate, 32, 8) == 3
           && Recorder::estimateDiskMinutes(reserve + 4 * minute, 96000, 24, 8) == 2,
           "Disk reserve, bit depth or rate changed the estimated capacity");
    expect(Recorder::estimateDiskMinutes(-1, rate, 24, 8) == -1 && Recorder::estimateDiskMinutes(0, rate, 24, 8) == 0
           && Recorder::estimateDiskMinutes(minute, rate, 24, 0) == -1, "Full and unknown volumes were confused");
}

/// Exercise date migration and undo independently of the host clock's resolution.
void projectDates(const juce::File& root)
{
    RecordingProject song;
    song.folder = root.getChildFile("Save dates");
    song.name = "First revision";
    const auto manifest = song.folder.getChildFile("project.json");
    expect(song.folder.createDirectory().wasOk() && song.save().wasOk()
           && song.createdAtMs > 0 && song.modifiedAtMs == song.createdAtMs, "Initial save dates missing");
    const auto created = song.createdAtMs;
    auto data = juce::JSON::parse(manifest);
    auto& fields = *data.getDynamicObject();
    const auto write = [&] { return manifest.replaceWithText(juce::JSON::toString(data)); };
    fields.removeProperty("createdAtMs");
    fields.removeProperty("modifiedAtMs");
    expect(write() && RecordingProject::load(manifest, song).wasOk() && song.createdAtMs == 0 && song.modifiedAtMs == 0,
           "Legacy project was rejected or assigned invented dates");
    std::vector<RecordingProject> undo { song }, redo;
    expect(song.save().wasOk(), "Legacy project did not migrate");
    const auto migrated = song.createdAtMs;
    const auto future = migrated + 60000;
    fields.setProperty("createdAtMs", migrated);
    fields.setProperty("modifiedAtMs", future);
    expect(write() && song.restoreEdit(undo, redo).wasOk() && song.createdAtMs == migrated && song.modifiedAtMs == future,
           "Undo rolled back creation or modification after a clock change");
    RecordingProject backup;
    expect(RecordingProject::load(song.folder.getChildFile("backups/project.previous.json"), backup).wasOk()
           && backup.createdAtMs == migrated && backup.modifiedAtMs == future, "Backup revision lost its save dates");
    song.startNewIdentity();
    expect(song.id != backup.id && song.createdAtMs == 0 && song.modifiedAtMs == 0, "Copy inherited source history");
    song.folder = root.getChildFile("Independent copy");
    expect(song.folder.createDirectory().wasOk() && song.save().wasOk() && song.createdAtMs >= created
           && song.createdAtMs == song.modifiedAtMs, "Independent copy did not receive new save dates");

    const auto reject = [&]
    {
        expect(write() && RecordingProject::load(manifest, song).failed() && song.folder != backup.folder,
               "Invalid save dates were accepted or replaced the open session");
    };
    fields.setProperty("modifiedAtMs", migrated - 1);
    reject();
    fields.setProperty("modifiedAtMs", "yesterday");
    reject();
    fields.removeProperty("modifiedAtMs");
    reject();
}

/// Verify exact region samples and cancellation before publication of a mix or a partial stem set.
void exportRegionAndCancellation(const RecordingProject& project)
{
    const ProjectLoop range { 11, 42 };
    const auto folder = project.folder.getChildFile("Region exports");
    expect(folder.createDirectory().wasOk(), "Could not prepare the region export fixture");
    const auto output = folder.getChildFile("Region.wav");
    float progress = 0.0f;
    const ExportControl trackProgress { {}, [&](float value)
    {
        expect(value >= progress && value <= 1.0f, "Project export progress moved outside its expected range");
        progress = value;
    } };
    expect(exportProjectMix(project, output, 32, trackProgress, range).wasOk() && progress == 1.0f,
           "Region mix did not complete and publish");
    auto region = AudioFilePlayer::openReader(output);
    auto source = mix(project);
    constexpr int frames = 31;
    juce::AudioBuffer<float> actual(2, frames), expected(2, frames);
    expect(region && region->lengthInSamples == frames && region->read(&actual, 0, frames, 0, true, true)
           && source->read(&expected, 0, frames, range.start, true, true),
           "Region output length or start frame changed");
    for (int channel = 0; channel < 2; ++channel)
        for (int frame = 0; frame < frames; ++frame)
            expect(actual.getSample(channel, frame) == expected.getSample(channel, frame), "Region changed the rendered samples");

    expect(exportProjectStems(project, folder, {}, range).wasOk(), "Region stem export failed");
    auto rhythm = AudioFilePlayer::openReader(folder.getChildFile("Example Song Stems/01 Rhythm.wav"));
    auto backing = AudioFilePlayer::openReader(folder.getChildFile("Example Song Stems/02 Backing.wav"));
    expect(rhythm && backing && rhythm->lengthInSamples == frames && backing->lengthInSamples == frames,
           "Region stems did not preserve a common origin and duration");
    expect(rhythm->read(&actual, 0, frames, 0, true, true)
           && std::abs(actual.getSample(0, 0) - expected.getSample(0, 0)) < 0.00001f,
           "Region stem did not start at the selected frame");

    const auto canceled = folder.getChildFile("Canceled");
    expect(canceled.createDirectory().wasOk(), "Could not prepare the cancellation fixture");
    const ExportControl cancelMix { [&] { return progress > 0.0f; }, trackProgress.progress };
    progress = 0.0f;
    const auto canceledMix = canceled.getChildFile("Canceled.wav");
    expect(exportProjectMix(project, canceledMix, 24, cancelMix, range).getErrorMessage() == "Export canceled."
           && progress > 0.0f && progress < 1.0f && !canceledMix.exists(),
           "Cancellation after the last block published a mix");

    const ExportControl cancelStems { [&] { return progress > 0.6f; }, trackProgress.progress };
    progress = 0.0f;
    expect(exportProjectStems(project, canceled, cancelStems).getErrorMessage() == "Export canceled."
           && progress > 0.6f && progress < 1.0f
           && canceled.findChildFiles(juce::File::findFilesAndDirectories, false).isEmpty(),
           "Stem export cancellation left a partial artifact");

    const auto invalid = folder.getChildFile("Invalid region.wav");
    expect(exportProjectMix(project, invalid, 24, {}, ProjectLoop { 5, project.end() + 1 }).failed()
           && !invalid.exists(), "Export accepted a range past the arrangement end");

    const auto normalized = folder.getChildFile("Normalized mono.wav");
    const ProjectMixExportOptions options { 44100, true, true, true, false };
    constexpr ProjectLoop longer { 512, 4512 };
    progress = 0.0f;
    expect(exportProjectMix(project, normalized, 16, trackProgress, longer, options).wasOk() && progress == 1.0f,
           "Normalized and dithered mixdown did not complete");
    auto mono = AudioFilePlayer::openReader(normalized);
    juce::AudioBuffer<float> monoResult(1, 3675);
    expect(mono && mono->sampleRate == 44100 && mono->numChannels == 1 && mono->bitsPerSample == 16
           && mono->lengthInSamples == monoResult.getNumSamples()
           && mono->read(&monoResult, 0, monoResult.getNumSamples(), 0, true, false)
           && std::abs(monoResult.getMagnitude(0, monoResult.getNumSamples()) - juce::Decibels::decibelsToGain(-1.0f)) < 0.0002f,
           "Mixdown used the wrong channel count, rate, duration or peak normalization");

    ProjectMixExportOptions padding;
    padding.tailMilliseconds = 50;
    const auto padded = folder.getChildFile("Padded.wav");
    expect(exportProjectMix(project, padded, 32, {}, range, padding).wasOk(), "Padded region export failed");
    auto paddedReader = AudioFilePlayer::openReader(padded);
    juce::AudioBuffer<float> tail(2, 2400);
    expect(paddedReader && paddedReader->lengthInSamples == frames + tail.getNumSamples()
           && paddedReader->read(&tail, 0, tail.getNumSamples(), frames, true, true)
           && tail.getMagnitude(0, tail.getNumSamples()) == 0.0f,
           "The mixdown tail altered the export boundary or included audio outside the range");

    const auto selected = folder.getChildFile("Selected stems");
    expect(selected.createDirectory().wasOk() && exportProjectStems(project, selected, {}, range, { false, { 0 } }).wasOk(),
           "Selected stem export failed");
    auto centered = AudioFilePlayer::openReader(selected.getChildFile("Example Song Stems/01 Rhythm.wav"));
    expect(centered && centered->lengthInSamples == frames && centered->read(&actual, 0, frames, 0, true, true)
           && std::abs(actual.getSample(0, 0) - expected.getSample(0, 0) * std::sqrt(0.5f)) < 0.00001f
           && actual.getSample(0, 0) == actual.getSample(1, 0)
           && !selected.getChildFile("Example Song Stems/02 Backing.wav").exists(),
           "The selected pre-fader stem used track pan, changed the region, or exported unselected tracks");

    auto grouped = project;
    grouped.name = "Grouped backing and guitar";
    grouped.folder = project.folder.getSiblingFile("Group Session");
    expect(project.folder.copyDirectoryTo(grouped.folder), "Could not prepare the group export project");
    for (auto& track : grouped.tracks)
        track.outputGroup = 1;
    grouped.groups[0] = { -6.0f, -0.25f, false, true };
    expect(grouped.save().wasOk() && RecordingProject::load(grouped.folder.getChildFile("project.json"), grouped).wasOk()
           && grouped.groups[0].solo && grouped.tracks.front().outputGroup == 1,
           "Track routing and group solo did not survive loading the manifest");
    const auto groupedReader = mix(grouped);
    expect(groupedReader->read(&actual, 0, frames, range.start, true, true), "Could not read grouped audio");
    const auto groupGain = juce::Decibels::decibelsToGain(-6.0f);
    for (int frame = 0; frame < frames; ++frame)
        expect(std::abs(actual.getSample(0, frame) - expected.getSample(0, frame) * groupGain) < 0.00001f
               && std::abs(actual.getSample(1, frame) - expected.getSample(1, frame) * groupGain * 0.75f) < 0.00001f,
               "Subgroup fader, balance, or solo differed from the direct mix");
    ProjectPlayback groupedPlayback;
    cueTracks(groupedPlayback, grouped, range.start);
    expect(groupedPlayback.start(ProjectPlayback::Mode::audition), "Could not start subgroup playback");
    juce::AudioBuffer<float> heard(2, frames);
    heard.clear();
    expect(groupedPlayback.mix(heard, 0, frames, ProjectPlayback::Mode::audition) == ProjectPlayback::Mix::rendered,
           "The subgroup interrupted timeline playback");
    expect(exportProjectStems(grouped, folder, {}, range, { true, {}, true }).wasOk(), "Group stem export failed");
    const auto combined = AudioFilePlayer::openReader(folder.getChildFile("Grouped backing and guitar Stems/Group 1.wav"));
    expect(combined && combined->lengthInSamples == frames && combined->read(&actual, 0, frames, 0, true, true),
           "The group stem lost its shared origin or duration");
    for (int channel = 0; channel < 2; ++channel)
        for (int frame = 0; frame < frames; ++frame)
            expect(std::abs(actual.getSample(channel, frame) - heard.getSample(channel, frame)) < 0.00001f,
                   "Group stem did not match the auditioned subgroup");

    juce::ChildProcess encoder;
    if (encoder.start(juce::StringArray { "ffmpeg", "-encoders" }) && encoder.readAllProcessOutput().contains("libmp3lame"))
    {
        const auto mp3 = folder.getChildFile("Mono.mp3");
        ProjectMixExportOptions mp3Options;
        mp3Options.mono = true;
        expect(exportProjectMix(project, mp3, 0, {}, longer, mp3Options).wasOk(), "Project MP3 export failed");
        auto decoded = AudioFilePlayer::openReader(mp3);
        expect(decoded && decoded->numChannels == 1 && decoded->sampleRate == rate,
               "The exported MP3 could not be decoded at the requested sample rate and channel count");
    }
}

/// Crossfade contiguous source audio without changing its level or altering source ranges.
void arrangementCrossfade(const RecordingProject& fixtureProject)
{
    auto project = fixtureProject;
    project.tracks.resize(1);
    auto& lane = project.tracks.front().clips;
    const auto original = lane.front();
    auto reference = mix(project);
    auto later = original;
    later.id = juce::Uuid().toString();
    later.start += 80;
    later.offset += 80;
    later.length = 120;
    later.fadeIn = 0;
    lane[0].length = 120;
    lane.push_back(later);
    expect(project.crossfade(0, 1, 0) && lane[0].fadeOut == 39 && lane[1].fadeIn == 39
           && lane[1].offset == later.offset && lane[1].start == later.start, "Crossfade altered the source region or used the wrong endpoints");
    constexpr int frames = 200;
    auto crossfaded = mix(project);
    juce::AudioBuffer<float> expected(2, frames), actual(2, frames);
    expect(reference->read(&expected, 0, frames, original.start, true, true)
           && crossfaded->read(&actual, 0, frames, original.start, true, true), "Could not read crossfade comparison");
    for (int frame = 0; frame < frames; ++frame)
        expect(std::abs(expected.getSample(0, frame) - actual.getSample(0, frame)) < 0.000001f,
               "Complementary crossfade created a level dip or discontinuity");
}

/// Verify fractional-tempo snapping, the largest saved lane height, and older project defaults.
void timelineSnapping(const RecordingProject& project)
{
    using Grid = ProjectTimelineSettings::Grid;
    auto grid = project;
    grid.folder = project.folder.getSiblingFile("Grid Session");
    expect(grid.folder.createDirectory().wasOk(), "Could not create timeline fixture directory");
    grid.timeline.grid = Grid::sixteenth;
    grid.tempo = 127.3;
    const auto step = grid.sampleRate * 60.0 / grid.tempo / 4.0;
    const auto gridPoint = std::llround(5000.0 * step);
    expect(grid.snapFrame(gridPoint + 15, 25) == gridPoint + 15, "Snap changed a frame while disabled");
    grid.timeline.snapGrid = true;
    expect(grid.snapFrame(gridPoint + 15, 25) == gridPoint, "Musical grid accumulated fractional-frame drift");
    grid.markers.push_back({ juce::Uuid().toString(), "Near grid", gridPoint + 20 });
    grid.timeline.snapMarkers = true;
    expect(grid.snapFrame(gridPoint + 10, 25) == gridPoint + 20
           && grid.snapFrame(gridPoint + 10, 5) == gridPoint, "Marker priority or tolerance was ignored");

    const auto& clip = grid.tracks[0].clips[0];
    grid.timeline.snapGrid = false;
    grid.timeline.snapMarkers = false;
    grid.timeline.snapClips = true;
    const auto end = clip.start + clip.length;
    expect(grid.snapFrame(end - 2, 5) == end && grid.snapFrame(end - 2, 5, clip.id) == end - 2,
           "Clip edge snapping included the moving clip's original edge");
    grid.timeline.snapGrid = true;
    grid.timeline.snapMarkers = true;
    grid.timeline.laneHeight = ProjectTimelineSettings::maximumLaneHeight;
    expect(grid.save().wasOk(), "Could not save timeline settings");
    RecordingProject reopened;
    const auto file = grid.folder.getChildFile("project.json");
    expect(RecordingProject::load(file, reopened).wasOk() && reopened.timeline.grid == Grid::sixteenth
           && reopened.timeline.snapGrid && reopened.timeline.snapMarkers && reopened.timeline.snapClips
           && reopened.timeline.laneHeight == ProjectTimelineSettings::maximumLaneHeight
           && reopened.tracks[0].clips[0].start == project.tracks[0].clips[0].start
           && reopened.tracks[0].clips[0].length == project.tracks[0].clips[0].length,
           "Timeline settings did not persist or changed existing clip placement");
    auto old = juce::JSON::parse(file.loadFileAsString());
    expect(old.getDynamicObject() != nullptr, "Could not read timeline test manifest");
    old.getDynamicObject()->removeProperty("timeline");
    const auto olderFile = grid.folder.getChildFile("Older project.json");
    expect(olderFile.replaceWithText(juce::JSON::toString(old)) && RecordingProject::load(olderFile, reopened).wasOk()
           && reopened.timeline.grid == Grid::seconds && !reopened.timeline.snapGrid
           && reopened.timeline.laneHeight == ProjectTimelineSettings::minimumLaneHeight
           && !reopened.timeline.snapMarkers && !reopened.timeline.snapClips,
           "An older project's default grid or snapping changed");
}

/// Remove a rig lane while keeping its DI, repair the loop pass, and reopen an empty project.
void arrangementTrackRemoval(const RecordingProject& project)
{
    auto edited = project;
    edited.folder = project.folder.getSiblingFile("Track Removal Session");
    expect(project.folder.copyDirectoryTo(edited.folder), "Could not copy the track removal fixture");
    const auto source = edited.tracks.front().clips.front();
    const auto take = juce::Uuid().toString(), singleLaneTake = juce::Uuid().toString();
    ProjectTrack wet, dry;
    wet.name = "Guitar";
    wet.role = ProjectTrackRole::guitar;
    wet.linkedTrack = dry.id;
    dry.name = "Guitar DI";
    dry.role = ProjectTrackRole::dry;
    dry.linkedTrack = wet.id;
    wet.clips.push_back(source);
    wet.clips.front().take = take;
    wet.clips.front().pass = 2;
    wet.clips.front().start = rate * 2;
    dry.clips.push_back(source);
    dry.clips.front().id = juce::Uuid().toString();
    dry.clips.front().take = take;
    dry.clips.front().pass = 1;
    auto extra = source;
    extra.id = juce::Uuid().toString();
    extra.take = singleLaneTake;
    extra.start = rate * 3;
    wet.clips.push_back(extra);
    edited.tracks = { wet, dry };
    edited.activePasses = { { take, 2 } };
    edited.loop = { rate * 2, edited.end() };
    edited.loopEnabled = true;
    expect(edited.validate().wasOk(), "Could not prepare a valid track removal fixture");

    expect(!edited.removeTrack(juce::Uuid().toString()) && edited.tracks.size() == 2,
           "An unknown track ID changed the arrangement");
    expect(edited.removeTrack(edited.tracks.front().id) && edited.save().wasOk(),
           "Could not remove and save a linked guitar track");
    RecordingProject reopened;
    const auto manifest = edited.folder.getChildFile("project.json");
    expect(RecordingProject::load(manifest, reopened).wasOk() && reopened.tracks.size() == 1
           && reopened.tracks.front().id == dry.id && reopened.tracks.front().linkedTrack.isEmpty()
           && reopened.tracks.front().clips.front().id == dry.clips.front().id
           && reopened.activePasses.at(take) == 1 && reopened.isActive(reopened.tracks.front().clips.front())
           && !reopened.loopEnabled && reopened.discardedTakes.contains(singleLaneTake)
           && !reopened.discardedTakes.contains(take) && reopened.resolveAsset(source.asset).existsAsFile(),
           "Track removal lost a surviving edit, left stale playback state, or removed source audio");
    expect(reopened.removeTrack(dry.id) && reopened.save().wasOk()
           && RecordingProject::load(manifest, edited).wasOk() && edited.tracks.empty()
           && edited.activePasses.empty() && edited.discardedTakes.contains(take)
           && edited.resolveAsset(source.asset).existsAsFile(),
           "Removing the final lane left stale take state or removed source audio");
}

/// A single audition must use the original sample clock even when the saved loop is enabled.
void regionAudition(RecordingProject project)
{
    project.loopEnabled = true;
    constexpr int first = 4319, length = 603, block = 511;
    const auto savedLoop = project.loop;
    auto result = juce::Result::ok();
    expect(!openProjectTracks(project, result, 0, project.end() + 1) && result.failed(),
           "Accepted an audition beyond the last clip");
    auto source = openProjectTracks(project, result, 0, first + length);
    expect(source && result.wasOk(), "Cannot prepare the region audition");
    ProjectPlayback playback;
    playback.cueTracks(std::move(source), project.mixSettings(), first);
    waitFor([&] { return playback.ready(); }, "Region audition did not buffer");
    expect(playback.start(ProjectPlayback::Mode::audition), "Cannot start region audition");
    juce::AudioBuffer<float> audio(2, block * 2), reference(2, length);
    audio.clear();
    expect(mix(project)->read(&reference, 0, length, first, true, true)
           && playback.mix(audio, 0, block, ProjectPlayback::Mode::audition) == ProjectPlayback::Mix::rendered
           && playback.mix(audio, block, block, ProjectPlayback::Mode::audition) == ProjectPlayback::Mix::exhausted,
           "Region audition looped or ended early");
    for (int channel = 0; channel < 2; ++channel)
        for (int i = 0; i < audio.getNumSamples(); ++i)
            expect(std::abs(audio.getSample(channel, i) - (i < length ? reference.getSample(channel, i) : 0.0f)) < 1.0e-6f,
                   "Audition moved a sample or read audio beyond the region");
    expect(playback.position() == first + length && playback.sourceEnd() == first + length
           && project.loopEnabled && project.loop == savedLoop, "Audition changed the loop or playhead endpoint");
}

/// Loop playback must wrap within a callback and leave overdubbing at the chosen project sample.
void loopPlayback(const RecordingProject& project)
{
    ProjectPlayback playback;
    const auto first = project.loop.end - 19;
    cueTracks(playback, project, first, project.loop);
    expect(playback.start(ProjectPlayback::Mode::audition), "Could not start loop playback");
    juce::AudioBuffer<float> mixed(2, 91), expected(2, 91);
    mixed.clear();
    expect(playback.mix(mixed, 0, 91, ProjectPlayback::Mode::audition) == ProjectPlayback::Mix::rendered,
           "Loop did not render across its endpoint");
    auto reader = mix(project);
    expect(reader->read(&expected, 0, 19, first, true, true)
           && reader->read(&expected, 19, 72, project.loop.start, true, true), "Loop reference could not be read");
    for (int channel = 0; channel < 2; ++channel)
        for (int i = 0; i < 91; ++i)
            expect(std::abs(mixed.getSample(channel, i) - expected.getSample(channel, i)) < 0.000001f,
                   "Loop duplicated or skipped a sample");
    expect(playback.position() == project.loop.start + 72, "Loop playhead did not wrap at the exact sample");
}

/// Hold decoding after the initial read-ahead to reproduce an underrun without relying on disk speed.
class StalledReader final : public juce::AudioFormatReader
{
public:
    explicit StalledReader(std::atomic<bool>& mayContinue) : AudioFormatReader(nullptr, "Stalled test audio"), release(mayContinue)
    {
        sampleRate = rate;
        lengthInSamples = rate;
        numChannels = 2;
        bitsPerSample = 32;
        usesFloatingPointData = true;
    }

    bool readSamples(int* const* dest, int channels, int offset, juce::int64 position, int count) override
    {
        while (position >= 16384 && !release.load())
            std::this_thread::sleep_for(1ms);
        for (int i = 0; i < channels; ++i)
            if (dest[i])
            {
                auto* samples = reinterpret_cast<float*>(dest[i]) + offset;
                for (int frame = 0; frame < count; ++frame)
                    samples[frame] = static_cast<float>(position + frame) * 0.00001f;
            }
        return true;
    }

private:
    std::atomic<bool>& release;
};

/// Retain only synchronized overdub blocks and resume audition at the exact sample after a decoder stall.
void underrun()
{
    std::atomic<bool> release { false };
    std::atomic<bool> resumeAudition { false };
    ProjectPlayback playback;
    const auto unblock = juce::ScopeGuard { [&] { release.store(true); resumeAudition.store(true); } };
    playback.cue(std::make_unique<StalledReader>(release), 0);
    waitFor([&] { return playback.ready(); }, "Initial stalled-source buffer did not prime");
    expect(playback.start(ProjectPlayback::Mode::overdub), "Could not start the underrun scenario");
    juce::AudioBuffer<float> rendered(2, 16384);
    rendered.clear();
    expect(playback.mix(rendered, 0, 512, ProjectPlayback::Mode::overdub) == ProjectPlayback::Mix::rendered,
           "The buffered first block did not play");
    rendered.clear();
    expect(playback.mix(rendered, 0, 16384, ProjectPlayback::Mode::overdub) == ProjectPlayback::Mix::interrupted
           && playback.position() == 512 && rendered.getMagnitude(0, 16384) == 0.0f,
           "An underrun played a partial block or advanced the project clock");
    release.store(true);

    playback.cue(std::make_unique<StalledReader>(resumeAudition), 0);
    waitFor([&] { return playback.ready(); }, "Could not prime the audition read-ahead");
    expect(playback.start(ProjectPlayback::Mode::audition)
           && playback.mix(rendered, 0, 512, ProjectPlayback::Mode::audition) == ProjectPlayback::Mix::rendered,
           "Audition did not render its initial samples");
    rendered.clear();
    expect(playback.mix(rendered, 0, 16384, ProjectPlayback::Mode::audition) == ProjectPlayback::Mix::buffering
           && playback.isBuffering() && playback.position() == 512 && rendered.getMagnitude(0, 16384) == 0.0f,
           "Audition did not hold its position while waiting for disk read-ahead");
    expect(playback.mix(rendered, 0, 512, ProjectPlayback::Mode::audition) == ProjectPlayback::Mix::buffering,
           "Audition played a smaller callback before sufficient audio was ready");
    resumeAudition.store(true);
    const auto deadline = std::chrono::steady_clock::now() + 4s;
    auto result = ProjectPlayback::Mix::buffering;
    while (result == ProjectPlayback::Mix::buffering && std::chrono::steady_clock::now() < deadline)
    {
        result = playback.mix(rendered, 0, 16384, ProjectPlayback::Mode::audition);
        if (result == ProjectPlayback::Mix::buffering)
            std::this_thread::sleep_for(1ms);
    }
    expect(result == ProjectPlayback::Mix::rendered && !playback.isBuffering() && playback.position() == 16896,
           "Audition did not resume after the source recovered");
    for (int frame = 0; frame < rendered.getNumSamples(); ++frame)
        expect(std::abs(rendered.getSample(0, frame) - (512 + frame) * 0.00001f) < 0.000001f,
               "Resuming audition skipped or replayed a sample");
}

/// Stream beyond the earlier two-minute playback failure using a real disk-backed backing WAV.
void longBackingPlayback(const juce::File& parent)
{
    constexpr int seconds = 185, sourceRate = 8000, block = 2048;
    const auto file = parent.getChildFile("Long backing fixture.wav");
    fixture(file, sourceRate, 1, sourceRate * seconds);
    RecordingProject project;
    project.folder = parent.getChildFile("Long backing test");
    project.name = "Long backing test";
    project.sampleRate = 44100;
    expect(project.folder.createDirectory().wasOk(), "Could not create long backing project");
    ProjectTrack backing;
    backing.name = "Backing";
    backing.role = ProjectTrackRole::backing;
    ProjectClip clip;
    expect(importProjectAudio(project, file, clip).wasOk(), "Could not import the long backing WAV");
    backing.clips.push_back(clip);
    project.tracks.push_back(std::move(backing));
    ProjectPlayback playback;
    cueTracks(playback, project, 0);
    expect(playback.start(ProjectPlayback::Mode::audition), "Could not start long backing playback");
    juce::AudioBuffer<float> output(2, block);
    while (playback.position() < clip.length)
    {
        const auto before = playback.position();
        output.clear();
        const auto result = playback.mix(output, 0, block, ProjectPlayback::Mode::audition);
        if (result == ProjectPlayback::Mix::buffering)
        {
            expect(playback.position() == before && output.getMagnitude(0, block) == 0.0f,
                   "Rebuffering advanced long backing playback");
            waitFor([&] { return playback.ready() || playback.failed(); }, "Long backing read-ahead did not refill");
            continue;
        }
        expect((result == ProjectPlayback::Mix::rendered || result == ProjectPlayback::Mix::exhausted)
               && playback.position() == std::min<std::int64_t>(clip.length, before + block)
               && output.getMagnitude(0, static_cast<int>(playback.position() - before)) > 0.05f,
               "Long backing playback lost samples or ended prematurely");
    }
    expect(playback.position() == std::int64_t(project.sampleRate) * seconds && playback.mode() == ProjectPlayback::Mode::stopped,
           "Long backing playback did not reach the exact final sample");
}

/// Verify audible lead-in, sample-accurate punch boundaries, and cleanup before the writer has captured anything.
void punchPreRoll(Processor& processor, const RecordingProject& fixture, const juce::File& path)
{
    auto project = fixture;
    project.loop = { 417, 2889 };
    project.recordingOffset = 0;
    auto& playback = *processor.standaloneProjectPlayback();
    auto& recorder = *processor.standaloneRecorder();
    auto expected = mix(project);
    const auto start = project.punchPreRollStart();
    const auto punchFrames = static_cast<int>(project.loop.end - project.loop.start);
    const auto signal = [&](int channel, std::int64_t frame)
    {
        const auto scale = channel == 0 ? 0.001f : -0.002f;
        return frame < project.loop.start ? 0.5f : scale * static_cast<float>(1 + frame % 123);
    };
    ProjectRecording placement;
    placement.projectId = project.id;
    placement.start = project.loop.start;
    placement.sampleRate = rate;
    placement.primaryTrack = project.tracks[0].id;
    placement.secondaryTrack = project.tracks[1].id;
    Recorder::StartOptions options;
    options.projectOverdub = true;
    options.projectFrameLimit = punchFrames;
    options.projectPreRollFrames = static_cast<int>(project.loop.start - start);
    options.projectJournal = placement.serialize();
    options.monoDryInput = 0;
    options.saveProcessed = false;
    options.saveMicrophone = true;
    const auto begin = [&]
    {
        cueTracks(playback, project, start);
        expect(playback.start(ProjectPlayback::Mode::overdub) && recorder.start(path, options), "Could not start punch pre-roll");
        waitFor([&] { return recorder.state() == Recorder::State::preRolling; }, "The punch writer did not start pre-roll");
    };
    juce::MidiBuffer midi;
    const auto process = [&](int count, bool compareOutput = true)
    {
        const auto first = playback.position();
        juce::AudioBuffer<float> input(2, count), wanted(2, count);
        for (int channel = 0; channel < 2; ++channel)
            for (int frame = 0; frame < count; ++frame)
                input.setSample(channel, frame, signal(channel, first + frame));
        checkedBlock(processor, input, midi);
        if (!compareOutput)
            return;
        const auto rendered = static_cast<int>(std::min<std::int64_t>(count, project.loop.end - first));
        wanted.clear();
        expect(expected->read(&wanted, 0, rendered, first, true, true), "Could not read punch backing reference");
        for (int channel = 0; channel < 2; ++channel)
            for (int frame = 0; frame < count; ++frame)
                expect(std::abs(wanted.getSample(channel, frame) - input.getSample(channel, frame)) < 0.00002f,
                       "Punch backing differed from the arrangement before or across a punch boundary");
    };
    begin();
    for (const auto count : { 113, 127, 124 })
        process(count);
    expect(recorder.state() == Recorder::State::preRolling && recorder.elapsedSeconds() == 0.0
           && playback.position() == 364, "Pre-roll captured audio or failed to advance the playhead");
    process(104);
    expect(recorder.state() == Recorder::State::recording && playback.position() == 468
           && std::llround(recorder.elapsedSeconds() * rate) == 51, "The punch started on the wrong sample inside the callback");
    while (playback.position() < project.loop.end)
        process(127);
    expect(playback.position() == project.loop.end, "Punch playback passed the recording endpoint");
    waitFor([&] { return recorder.state() == Recorder::State::saved; }, "The punch did not finalize");
    const auto take = recorder.latestTake();
    expect(take && take->frames == punchFrames, "The punch saved pre-roll or post-roll frames");
    const std::array files { take->dryFile(), take->microphoneFile() };
    for (int channel = 0; channel < 2; ++channel)
    {
        auto reader = AudioFilePlayer::openReader(files[static_cast<std::size_t>(channel)]);
        juce::AudioBuffer<float> captured(1, punchFrames);
        expect(reader && reader->lengthInSamples == punchFrames && reader->read(&captured, 0, punchFrames, 0, true, false),
               "Could not read an aligned punch stem");
        for (int frame = 0; frame < punchFrames; ++frame)
            expect(std::abs(captured.getSample(0, frame) - signal(channel, project.loop.start + frame)) < 0.00001f,
                   "A stem included pre-roll audio or started at the wrong source sample");
    }
    expect(placeProjectRecording(project, placement, *take).wasOk()
           && project.tracks[0].clips.back().start == project.loop.start, "The punch was placed at the lead-in instead of the punch point");
    const auto folders = path.findChildFiles(juce::File::findDirectories, false).size();
    begin();
    process(37);
    recorder.stop();
    waitFor([&] { return recorder.state() == Recorder::State::idle; }, "Stopping during punch pre-roll did not return to idle");
    begin();
    process(37, false);
    playback.stop();
    process(128, false);
    waitFor([&] { return recorder.state() == Recorder::State::idle; }, "Interrupted punch pre-roll did not return to idle");
    expect(recorder.notice().contains("playback stalled") && path.findChildFiles(juce::File::findDirectories, false).size() == folders
           && recorder.latestTake()->folder == take->folder, "An unrecorded punch left a phantom take or lost the playback error");
}

/// Exercise the audio callback with a stereo interface layout, software input mute, and distinct input signals.
void overdub(const RecordingProject& project)
{
    {
        Processor hosted;
        expect(hosted.standaloneProjectPlayback() == nullptr, "Project playback was created for a plug-in host");
    }
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    Processor processor;
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    auto layout = processor.getBusesLayout();
    layout.inputBuses.set(0, juce::AudioChannelSet::stereo());
    expect(processor.setBusesLayout(layout), "Standalone stereo input layout is unsupported");
    processor.setMonitorMuted(true);
    processor.prepareToPlay(rate, 128);
    auto& playback = *processor.standaloneProjectPlayback();
    auto& recorder = *processor.standaloneRecorder();
    expect(recorder.inputChannels() == 2, "Stereo audio device inputs were not published");

    const auto path = project.folder.getChildFile("takes");
    expect(path.createDirectory().wasOk(), "Could not create a takes folder");
    constexpr std::int64_t position = 417;
    auto expected = mix(project);
    cueTracks(playback, project, position);
    expect(playback.start(ProjectPlayback::Mode::overdub), "Could not start project transport");
    auto& practiceBacking = processor.standalonePractice()->backingTrack();
    expect(practiceBacking.load(project.resolveAsset(project.tracks[1].clips.front().asset)).wasOk() && practiceBacking.play(),
           "Could not arm the Practice playback overlap fixture");
    Recorder::StartOptions options;
    options.saveMicrophone = true;
    options.monoDryInput = 0;
    options.projectOverdub = true;
    options.projectFrameLimit = 224;
    expect(recorder.start(path, options), "Could not start the overdub");
    waitFor([&] { return recorder.state() == Recorder::State::recording; }, "Take writer did not start");

    juce::MidiBuffer midi;
    const auto process = [&](int count, std::int64_t first)
    {
        juce::AudioBuffer<float> input(2, count), wanted(2, count);
        input.clear();
        for (int frame = 0; frame < count; ++frame)
        {
            input.setSample(0, frame, frame == 1 ? 0.36f : 0.0f);
            input.setSample(1, frame, frame == 3 ? -0.5f : 0.0f);
        }
        checkedBlock(processor, input, midi);
        expect(expected->read(&wanted, 0, count, first, true, true), "Backing read failed");
        for (int channel = 0; channel < 2; ++channel)
            for (int frame = 0; frame < count; ++frame)
                expect(std::abs(wanted.getSample(channel, frame) - input.getSample(channel, frame)) < 0.00002f,
                       "Overdub backing was silent, mixed with input mute, or played at the wrong sample");
    };
    process(79, position);
    recorder.togglePause();
    juce::AudioBuffer<float> paused(2, 64);
    paused.clear();
    checkedBlock(processor, paused, midi);
    expect(playback.position() == position + 79 && paused.getMagnitude(0, 64) == 0.0f,
           "Paused recording advanced the arrangement");
    recorder.togglePause();
    process(128, position + 79);
    process(17, position + 207);
    expect(practiceBacking.position() == 0.0, "Practice replayed the arrangement backing during an overdub");
    expect(!recorder.isRecordingWithBacking(), "Project capture used the Practice transport");
    expect(recorder.state() == Recorder::State::punchComplete || recorder.state() == Recorder::State::saved,
           "Punch did not stop on the selected project frame");
    waitFor([&] { return recorder.state() == Recorder::State::saved; }, "Overdub was not saved");
    const auto take = recorder.latestTake();
    expect(take && take->frames == 224 && take->hasDry && take->hasProcessed && take->hasMicrophone,
           "The synchronized stems did not finalize together");
    auto dry = AudioFilePlayer::openReader(take->dryFile());
    auto mic = AudioFilePlayer::openReader(take->microphoneFile());
    juce::AudioBuffer<float> result(1, 224);
    expect(dry && dry->numChannels == 1 && dry->read(&result, 0, 224, 0, true, false)
           && std::abs(result.getSample(0, 1) - 0.36f) < 0.00001f && result.getSample(0, 3) == 0.0f,
           "First input was not saved as an isolated mono stem");
    expect(mic && mic->numChannels == 1 && mic->read(&result, 0, 224, 0, true, false)
           && std::abs(result.getSample(0, 82) + 0.5f) < 0.00001f && result.getSample(0, 80) == 0.0f,
           "Second input was not saved as an independent aligned mono stem");
    punchPreRoll(processor, project, path);

    auto stereoProject = project;
    stereoProject.folder = project.folder.getSiblingFile("Stereo Capture");
    ProjectTrack stereoTrack;
    stereoTrack.name = "Stereo inputs";
    stereoTrack.role = ProjectTrackRole::stereoInputs;
    stereoTrack.monitorInput = true;
    stereoTrack.pan = -0.5f;
    stereoProject.tracks.push_back(stereoTrack);
    const auto stereoPath = stereoProject.folder.getChildFile("takes");
    expect(stereoPath.createDirectory().wasOk(), "Could not create a stereo capture project");
    const auto stereoLane = static_cast<int>(stereoProject.tracks.size()) - 1;
    const auto stereoMonitor = stereoProject.inputMonitorMix(std::array { stereoLane, -1 });
    expect(stereoMonitor.active && stereoMonitor.rigInput == -1
           && stereoMonitor.gains[ProjectInputMonitorMix::inputOne] == Stereo { 1.0f, 0.0f }
           && stereoMonitor.gains[ProjectInputMonitorMix::inputTwo] == Stereo { 0.0f, 0.5f },
           "Stereo input monitoring collapsed or crossed interface channels");
    cueTracks(playback, project, position);
    expect(playback.start(ProjectPlayback::Mode::overdub), "Could not cue a stereo-input overdub");
    options.saveMicrophone = false;
    options.saveProcessed = false;
    options.monoDryInput = -1;
    options.projectFrameLimit = 79;
    expect(recorder.start(stereoPath, options), "Could not start stereo-input capture");
    waitFor([&] { return recorder.state() == Recorder::State::recording; }, "Stereo capture writer did not start");
    process(79, position);
    waitFor([&] { return recorder.state() == Recorder::State::saved; }, "Stereo capture was not saved");
    const auto stereoTake = recorder.latestTake().value();
    auto pair = AudioFilePlayer::openReader(stereoTake.dryFile());
    juce::AudioBuffer<float> samples(2, 79);
    expect(pair && pair->numChannels == 2 && pair->read(&samples, 0, 79, 0, true, true)
           && std::abs(samples.getSample(0, 1) - 0.36f) < 0.00001f && samples.getSample(1, 1) == 0.0f
           && std::abs(samples.getSample(1, 3) + 0.5f) < 0.00001f && samples.getSample(0, 3) == 0.0f,
           "Stereo capture WAV did not retain the original left and right inputs");
    ProjectRecording placement;
    placement.projectId = stereoProject.id;
    placement.sampleRate = rate;
    placement.primaryTrack = stereoTrack.id;
    placement.start = position;
    RecordingProject restored;
    expect(placeProjectRecording(stereoProject, placement, stereoTake).wasOk() && stereoProject.save().wasOk()
           && RecordingProject::load(stereoProject.folder.getChildFile("project.json"), restored).wasOk()
           && restored.tracks.back().role == ProjectTrackRole::stereoInputs
           && restored.tracks.back().clips.size() == 1 && restored.tracks.back().clips[0].start == position
           && restored.tracks.back().takeCount == 1 && restored.tracks.back().clips[0].takeNumber == 1,
           "Stereo take did not reopen on its own arrangement lane");
    processor.releaseResources();
}

/// Exercise the four-output standalone layout with inputs 3 and 4 aliasing the headphone buffer.
/// Check the pre-fader tap, mute ramps, metronome isolation and device-change disarm independently.
void headphoneCue(const juce::File& base)
{
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    Processor processor;
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    Processor hosted;
    auto layout = hosted.getBusesLayout();
    layout.outputBuses.set(0, juce::AudioChannelSet::canonicalChannelSet(4));
    expect(!hosted.checkBusesLayoutSupported(layout), "Standalone headphone outputs leaked into a plug-in layout");
    constexpr int frames = 512;
    processor.setPlayConfigDetails(4, 4, rate, frames);
    processor.setMonitorMuted(false);
    processor.prepareToPlay(rate, frames);
    auto& recorder = *processor.standaloneRecorder();
    auto& playback = *processor.standaloneProjectPlayback();
    expect(playback.cueAvailable() && !playback.cueEnabled() && recorder.inputChannels() == 4, "Incorrect initial output pair");

    RecordingProject project;
    project.name = "Headphones";
    project.folder = base.getChildFile(project.name);
    const auto folder = project.folder.getChildFile("takes");
    const auto file = project.folder.getChildFile("audio/Backing.wav");
    expect(folder.createDirectory().wasOk() && file.getParentDirectory().createDirectory().wasOk(), "Cannot stage cue project");
    fixture(file, rate, 2, rate);
    ProjectTrack backing;
    backing.name = "Band";
    backing.clips.emplace_back().asset = "audio/Backing.wav";
    backing.clips.front().length = rate;
    backing.gainDb = -60;
    backing.pan = -1;
    backing.outputGroup = 1;
    backing.automation.invert = true;
    backing.cueSend = 0.5f;
    ProjectTrack input;
    input.name = "Keys";
    input.role = ProjectTrackRole::stereoInputs;
    input.inputFirst = 2;
    input.monitorInput = true;
    input.gainDb = -60;
    input.cueSend = 0.25f;
    project.groups.front().gainDb = -60;
    project.tracks = { backing, input };
    project.masterMute = true;
    expect(project.save().wasOk() && RecordingProject::load(project.folder.getChildFile("project.json"), project).wasOk()
           && project.tracks[0].cueSend == 0.5f && project.tracks[1].cueSend == 0.25f, "Lost saved headphone sends");
    auto invalid = project;
    invalid.tracks.front().cueSend = 1.01f;
    expect(invalid.validate().failed(), "An excessive headphone send was accepted");
    auto reference = AudioFilePlayer::openReader(file);
    juce::AudioBuffer<float> dry(2, frames), audio(4, frames);
    expect(reference && reference->read(&dry, 0, frames, 0, true, true), "Cannot read backing");
    juce::MidiBuffer midi;
    const auto render = [&]
    {
        audio.clear();
        std::fill_n(audio.getWritePointer(2), frames, 0.25f);
        std::fill_n(audio.getWritePointer(3), frames, -0.5f);
        checkedBlock(processor, audio, midi);
    };
    render();
    expect(audio.getMagnitude(2, 0, frames) == 0 && audio.getMagnitude(3, 0, frames) == 0, "Unarmed pair passed device inputs");
    playback.setCueEnabled(true);
    playback.setInputMonitor(project.inputMonitorMix(std::array { 1 }));
    cueTracks(playback, project, 0);
    expect(playback.start(ProjectPlayback::Mode::overdub), "Cannot start headphone overdub");
    Recorder::StartOptions options;
    options.projectInput = RecorderInputRange { 2, 2 };
    options.projectOverdub = true;
    options.projectFrameLimit = frames;
    options.saveProcessed = false;
    options.bitsPerSample = 32;
    expect(recorder.start(folder, options), "Cannot arm aliased stereo inputs");
    waitFor([&] { return recorder.state() == Recorder::State::recording; }, "Cue writer did not open");
    render();
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 480; i < frames; ++i)
        {
            const auto expected = (ch == 0 ? 0.25f : -0.5f) * input.cueSend - dry.getSample(ch, i) * backing.cueSend;
            expect(std::abs(audio.getSample(ch + 2, i) - expected) < 1e-6f && std::abs(audio.getSample(ch, i)) < 0.001f,
                   "Pre-fader headphone signal crossed the master or lost input polarity");
        }
    expect(playback.readMeters().tracks[0].cuePeak > 0.04f, "Missing playback send meter");
    waitFor([&] { return recorder.state() == Recorder::State::saved; }, "Headphone overdub did not finish");
    const auto take = recorder.latestTake().value();
    auto raw = AudioFilePlayer::openReader(take.dryFile());
    expect(raw && raw->numChannels == 2 && raw->lengthInSamples == frames && raw->read(&dry, 0, frames, 0, true, true),
           "Cue routing altered the recording format");
    for (int i = 0; i < frames; ++i)
        expect(dry.getSample(0, i) == 0.25f && dry.getSample(1, i) == -0.5f, "Headphones contaminated the raw stereo take");
    project.tracks[0].mute = project.tracks[1].mute = true;
    playback.setMixerSettings(project.mixSettings());
    playback.setInputMonitor(project.inputMonitorMix(std::array { 1 }));
    render();
    expect(audio.getMagnitude(2, 480, 32) == 0 && audio.getMagnitude(3, 480, 32) == 0, "Mute did not silence headphone sends");
    playback.stop();
    processor.standalonePractice()->metronome().setEnabled(true);
    cueTracks(playback, project, 0);
    expect(playback.start(ProjectPlayback::Mode::audition), "Cannot start cue click");
    render();
    expect(audio.getMagnitude(0, 0, frames) == 0 && audio.getMagnitude(1, 0, frames) == 0
           && audio.getMagnitude(2, 0, frames) > 0.001f, "Cue click leaked into the master or was silent");
    auto bounce = mix(project);
    expect(bounce->read(&dry, 0, frames, 0, true, true) && dry.getMagnitude(0, frames) == 0, "Headphone mix reached the export");
    processor.releaseResources();
    processor.setPlayConfigDetails(4, 2, rate, frames);
    processor.prepareToPlay(rate, frames);
    playback.setCueEnabled(true);
    expect(!playback.cueAvailable() && !playback.cueEnabled(), "A stereo device retained the separate cue");
    processor.releaseResources();
}

/// Exercise wider standalone capture, including exact source routing and recovery of all committed stems.
void wideInputOverdub(const RecordingProject& fixtureProject)
{
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    Processor processor;
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    Processor hosted;
    const auto sixInputs = juce::AudioChannelSet::canonicalChannelSet(6);
    auto pluginLayout = hosted.getBusesLayout();
    pluginLayout.inputBuses.set(0, sixInputs);
    const juce::AudioProcessor::BusesLayout layout { { sixInputs }, { juce::AudioChannelSet::stereo() } };
    expect(!hosted.checkBusesLayoutSupported(pluginLayout) && processor.checkBusesLayoutSupported(layout),
           "Standalone device negotiation or hosted bus validation rejected the expected layout");
    processor.setPlayConfigDetails(6, 2, rate, 128);
    auto overflow = layout;
    overflow.inputBuses.set(0, juce::AudioChannelSet::discreteChannels(maximumRecorderInputs + 1));
    expect(!processor.setBusesLayout(overflow), "The standalone accepted more inputs than its capture limit");
    processor.setMonitorMuted(true);
    processor.prepareToPlay(rate, 128);
    auto& playback = *processor.standaloneProjectPlayback();
    auto& recorder = *processor.standaloneRecorder();
    expect(recorder.inputChannels() == 6, "The wide device was truncated before reaching Recorder");

    RecordingProject project;
    project.name = "Wide Inputs";
    project.folder = fixtureProject.folder.getSiblingFile(project.name);
    const auto folder = project.folder.getChildFile("takes");
    expect(folder.createDirectory().wasOk(), "Could not create a wide-input take fixture");
    ProjectTrack backing;
    backing.name = "Backing";
    backing.role = ProjectTrackRole::backing;
    ProjectClip backingClip;
    expect(importProjectAudio(project, fixtureProject.resolveAsset(fixtureProject.tracks[1].clips.front().asset), backingClip).wasOk(),
           "Could not import the backing for a wide-input overdub");
    backing.clips.push_back(backingClip);
    project.tracks.push_back(std::move(backing));
    const auto track = [&](juce::String name, ProjectTrackRole role, int input)
    {
        ProjectTrack lane;
        lane.name = std::move(name);
        lane.role = role;
        lane.inputFirst = input;
        lane.monitorInput = true;
        project.tracks.push_back(std::move(lane));
    };
    track("Guitar", ProjectTrackRole::guitar, 1);
    track("Mic", ProjectTrackRole::inputOne, 2);
    track("Stereo Keys", ProjectTrackRole::stereoInputs, 3);
    track("Bass DI", ProjectTrackRole::dry, 5);
    expect(project.save().wasOk(), "Could not save the wide hardware assignments");
    RecordingProject loaded;
    expect(RecordingProject::load(project.folder.getChildFile("project.json"), loaded).wasOk()
           && loaded.tracks[2].inputRange().first == 2 && loaded.tracks[3].inputRange().channels == 2
           && loaded.tracks[4].inputRange().first == 5,
           "Saved assignments changed the enabled channel ordinals or stereo pair");

    const auto routing = project.inputMonitorMix(std::array { 1, 2, 3, 4 });
    expect(routing.rigInput == 1 && routing.gains[4] == Stereo { 1.0f, 0.0f }
           && routing.gains[5] == Stereo { 0.0f, 1.0f } && routing.gains[6][0] > 0.7f,
           "The cue mix did not preserve the stereo pair or the sixth input");
    ProjectPlayback monitor;
    monitor.prepareInputMonitor(rate, 512);
    monitor.setInputMonitor(routing);
    juce::AudioBuffer<float> raw(6, 512), heard(2, 512);
    raw.clear();
    heard.clear();
    for (int i = 0; i < raw.getNumSamples(); ++i)
    {
        raw.setSample(3, i, 0.25f);
        raw.setSample(4, i, -0.5f);
        raw.setSample(5, i, 0.125f);
    }
    monitor.stageInputMonitor(raw, 6, false);
    expect(monitor.mixInputMonitor(heard, true)
           && std::abs(heard.getSample(0, 511) - (0.25f + std::sqrt(0.5f) * 0.125f)) < 0.00001f
           && std::abs(heard.getSample(1, 511) - (-0.5f + std::sqrt(0.5f) * 0.125f)) < 0.00001f,
           "The callback did not monitor raw channels beyond the stereo output");

    constexpr auto start = 79;
    constexpr auto frames = 923;
    ProjectRecording recording;
    recording.projectId = project.id;
    recording.primaryTrack = project.tracks[1].id;
    recording.additionalTracks = { project.tracks[2].id, project.tracks[3].id, project.tracks[4].id };
    recording.start = start;
    recording.sampleRate = rate;
    recording.dual = true;
    recording.wetLatency = processor.getLatencySamples();
    Recorder::StartOptions options;
    options.projectInput = project.tracks[1].inputRange();
    options.additionalInputs = { { 2, 1 }, { 3, 2 }, { 5, 1 } };
    options.projectOverdub = true;
    options.projectFrameLimit = frames;
    options.projectJournal = recording.serialize();
    auto invalid = options;
    invalid.additionalInputs.back() = { 4, 1 };
    expect(!recorder.start(folder, invalid), "A conflicting hardware assignment reserved the same channel twice");
    invalid.additionalInputs.back() = { 6, 1 };
    expect(!recorder.start(folder, invalid), "A disconnected input was accepted at take start");
    cueTracks(playback, project, start);
    expect(playback.start(ProjectPlayback::Mode::overdub) && recorder.start(folder, options), "Could not start the wide overdub");
    waitFor([&] { return recorder.state() == Recorder::State::recording; }, "The wide-input writer did not start");
    const auto amplitude = [](int channel) { return static_cast<float>(channel + 1) * 0.0625f; };
    juce::MidiBuffer midi;
    auto reference = mix(project);
    for (int at = 0; at < frames;)
    {
        const auto count = std::min(128, frames - at);
        juce::AudioBuffer<float> inputs(6, count), expected(2, count);
        inputs.clear();
        if (at == 0)
            for (int channel = 0; channel < 6; ++channel)
                inputs.setSample(channel, 3, amplitude(channel));
        processor.processBlockBypassed(inputs, midi);
        expect(reference->read(&expected, 0, count, start + at, true, true), "Could not read the overdub backing");
        for (int channel = 0; channel < 2; ++channel)
            for (int frame = 0; frame < count; ++frame)
                expect(std::abs(inputs.getSample(channel, frame) - expected.getSample(channel, frame)) < 0.00002f,
                       "Wide capture changed the backing timing or leaked an input into muted monitoring");
        at += count;
    }
    waitFor([&] { return recorder.state() == Recorder::State::saved; }, "The wide-input writer did not finish");
    const auto take = recorder.latestTake().value();
    expect(take.frames == frames && take.hasDry && take.hasProcessed && take.additionalInputs[2],
           "A requested wide-input stem was not committed");
    const auto verifyStem = [&](const juce::File& file, int input, int channels)
    {
        auto reader = AudioFilePlayer::openReader(file);
        juce::AudioBuffer<float> samples(channels, frames);
        expect(reader && reader->numChannels == static_cast<unsigned>(channels) && reader->lengthInSamples == frames
               && reader->read(&samples, 0, frames, 0, true, channels == 2), "A saved input stem changed format or length");
        for (int channel = 0; channel < channels; ++channel)
            expect(std::abs(samples.getSample(channel, 3) - amplitude(input + channel)) < 0.00001f
                   && samples.getSample(channel, 4) == 0.0f, "A stem recorded the wrong raw input or included playback");
    };
    verifyStem(take.dryFile(), 1, 1);
    verifyStem(take.additionalInputFile(0), 2, 1);
    verifyStem(take.additionalInputFile(1), 3, 2);
    verifyStem(take.additionalInputFile(2), 5, 1);
    {
        auto wet = AudioFilePlayer::openReader(take.wetFile());
        juce::AudioBuffer<float> rendered(2, 1);
        expect(wet && wet->read(&rendered, 0, 1, recording.wetLatency + 3, true, true)
               && std::abs(rendered.getSample(0, 0) - amplitude(1)) < 0.00001f
               && std::abs(rendered.getSample(1, 0) - amplitude(1)) < 0.00001f,
               "The single live rig did not receive the assigned second input on both sides");
    }
    expect(placeProjectRecording(loaded, recording, take).wasOk() && loaded.tracks.size() == 6,
           "The project could not place all wide-interface stems and the linked guitar DI");
    for (int index : { 2, 3, 4 })
    {
        const auto& clip = loaded.tracks[static_cast<std::size_t>(index)].clips.front();
        expect(clip.start == start && clip.length == frames && clip.take == recording.id,
               "A wide input was placed outside the synchronized take");
    }

    expect(take.additionalInputFile(1).moveFileTo(take.additionalInputFile(1, true)), "Could not prepare the stereo checkpoint");
    const auto recovered = findProjectRecoveries(project);
    juce::String warning;
    expect(recovered.size() == 1 && recoverProjectRecording(project, recovered.front(), warning).wasOk()
           && warning.isEmpty() && project.tracks[3].clips.size() == 1 && take.additionalInputFile(1, true).existsAsFile(),
           "Recovery did not restore the numbered stereo stem while preserving its checkpoint");
    verifyStem(project.resolveAsset(project.tracks[3].clips.front().asset), 3, 2);
    processor.releaseResources();
}

/// Verify a Record shortcut session and a later New project action before any audio device is active.
void quickSession(const juce::File& folder)
{
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    Processor processor;
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    processor.prepareToPlay(rate, 128);
    processor.setMeasuredLoopbackFrames(211, rate);
    expect(processor.measuredLoopbackFrames(rate) == 211 && processor.measuredLoopbackFrames(44100) == 0,
           "The measured offset was unavailable at its rate or available at a different rate");
    const auto projects = folder.getChildFile("Automatic project library");
    ui::RecordingProjectView view(processor, [&projects] { return projects; });
    expect(!view.hasProject() && !projects.exists() && view.transport().canRecord,
           "An empty Recorder required a project before enabling Record");
    view.recordAtPlayhead();
    const auto sessions = projects.findChildFiles(juce::File::findDirectories, false);
    expect(view.hasProject() && view.transport().canStop && sessions.size() == 1,
           "A single Record action did not create and cue a project");
    RecordingProject project;
    expect(RecordingProject::load(sessions[0].getChildFile("project.json"), project).wasOk()
           && project.sampleRate == rate && project.tracks.size() == 1 && project.tracks[0].role == ProjectTrackRole::guitar,
           "The automatic session did not save its initial guitar lane or device sample rate");
    view.recordAtPlayhead();
    expect(projects.findChildFiles(juce::File::findDirectories, false).size() == 1,
           "Pressing Record again while buffering created a duplicate session");
    view.stopAndRewind();
    expect(view.transport().canRecord, "The automatic guitar lane did not stay armed after canceling the start");
    processor.releaseResources();
    expect(processor.measuredLoopbackFrames(rate) == 0, "Device release retained a stale measurement");
    expect(view.createNewProject() && view.hasProject() && !view.transport().canStop,
           "New project did not open an idle arrangement without an active audio device");
    const auto newSessions = projects.findChildFiles(juce::File::findDirectories, false);
    expect(newSessions.size() == 2 && newSessions.contains(sessions[0]), "New project did not retain the first session");
    const auto second = newSessions[0] == sessions[0] ? newSessions[1] : newSessions[0];
    RecordingProject opened;
    expect(RecordingProject::load(second.getChildFile("project.json"), opened).wasOk() && opened.id != project.id
           && opened.tracks.size() == 1 && opened.tracks[0].role == ProjectTrackRole::guitar && opened.end() == 0,
           "New project did not save a distinct, editable arrangement");
    using Layout = ui::RecordingProjectView::Template;
    for (auto layout : { Layout::solo, Layout::rhythm, Layout::vocal })
        expect(view.createFromTemplate(layout) && !view.transport().canRecord, "A template failed or armed an input");
    expect(RecordingProject::load(projects.getChildFile("Double-tracked rhythm/project.json"), opened).wasOk()
        && opened.tracks.size() == 2 && opened.tracks[0].pan == -1 && opened.tracks[1].pan == 1
        && opened.tracks[1].outputGroup == 1 && opened.resolveAsset(opened.tracks[0].rig).existsAsFile()
        && opened.tracks[0].inputRange().overlaps(opened.tracks[1].inputRange()), "Incorrect double-track template");
    const auto source = opened.resolveAsset(opened.tracks[0].rig).getSiblingFile("Dry DI.wav");
    fixture(source, rate, 1, 500);
    const auto empty = projects.getChildFile("Template copy");
    expect(exportPortableProject(opened, empty, true).wasOk()
        && empty.findChildFiles(juce::File::findFiles, true, "*.wav").isEmpty(), "Template disclosed a source recording");
}

/// Verify that monitor faders affect live inputs, while saved takes play without those inputs.
void inputMonitoring(const RecordingProject& fixture)
{
    auto project = fixture;
    project.folder = fixture.folder.getSiblingFile("Input Monitor Session");
    project.name = "Input Monitor Session";
    expect(fixture.folder.copyDirectoryTo(project.folder), "Could not prepare monitor project");
    auto& first = project.tracks[0];
    auto& second = project.tracks[1];
    first.role = ProjectTrackRole::guitar;
    expect(first.monitorsInput() && project.inputMonitorMix(std::array { 0, -1 }).rigInput == 0,
           "An armed guitar did not default to monitoring its mono input through the rig");
    first.role = ProjectTrackRole::dry;
    second.role = ProjectTrackRole::inputTwo;
    const auto off = project.inputMonitorMix(std::array { 0, 1 });
    expect(off.active && off.gains[ProjectInputMonitorMix::inputOne][0] == 0.0f
           && off.gains[ProjectInputMonitorMix::inputTwo][1] == 0.0f,
           "Raw monitoring was enabled by default");
    first.monitorInput = true;
    second.monitorInput = true;
    first.gainDb = -6.0f;
    first.pan = -1.0f;
    second.pan = 1.0f;
    project.masterMute = true;
    expect(project.save().wasOk(), "Could not save the input monitor preferences");
    RecordingProject loaded;
    expect(RecordingProject::load(project.folder.getChildFile("project.json"), loaded).wasOk()
           && loaded.tracks[0].monitorsInput() && loaded.tracks[1].monitorsInput(),
           "Monitoring choices did not persist in the project");

    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    Processor processor;
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    auto layout = processor.getBusesLayout();
    layout.inputBuses.set(0, juce::AudioChannelSet::stereo());
    expect(processor.setBusesLayout(layout), "Could not enable the two monitor input channels");
    processor.setMonitorMuted(false);
    processor.prepareToPlay(rate, 512);
    auto& playback = *processor.standaloneProjectPlayback();
    auto& recorder = *processor.standaloneRecorder();
    juce::MidiBuffer midi;
    constexpr float inputOne = 0.25f, inputTwo = -0.125f;
    const auto render = [&](int frames)
    {
        juce::AudioBuffer<float> buffer(2, frames);
        juce::FloatVectorOperations::fill(buffer.getWritePointer(0), inputOne, frames);
        juce::FloatVectorOperations::fill(buffer.getWritePointer(1), inputTwo, frames);
        checkedBlock(processor, buffer, midi);
        return buffer;
    };
    const auto assertSamples = [&](const auto& buffer, int frame, float left, float right)
    {
        expect(std::abs(buffer.getSample(0, frame) - left) < 0.00001f
               && std::abs(buffer.getSample(1, frame) - right) < 0.00001f,
               "The input monitor rendered the wrong source, gain, or output channel");
    };
    const auto left = juce::Decibels::decibelsToGain(first.gainDb) * inputOne;
    playback.setInputMonitor(project.inputMonitorMix(std::array { 0, 1 }));
    assertSamples(render(512), 511, left, inputTwo);

    second.monitorInput = false;
    playback.setInputMonitor(project.inputMonitorMix(std::array { 0, 1 }));
    const auto fading = render(512);
    expect(std::abs(fading.getSample(1, 0) - inputTwo) < 0.001f, "Monitor toggle did not ramp its level");
    assertSamples(fading, 511, left, 0.0f);
    second.monitorInput = true;
    second.solo = true;
    playback.setInputMonitor(project.inputMonitorMix(std::array { 0, 1 }));
    assertSamples(render(512), 511, 0.0f, inputTwo);

    second.solo = false;
    playback.setInputMonitor(project.inputMonitorMix(std::array { 0, 1 }));
    assertSamples(render(512), 511, left, inputTwo);

    auto audition = project;
    audition.masterMute = false;
    constexpr int auditionStart = 417, auditionFrames = 512;
    auto expectedMix = mix(audition);
    juce::AudioBuffer<float> savedMix(2, auditionFrames);
    expect(expectedMix->read(&savedMix, 0, auditionFrames, auditionStart, true, true)
               && savedMix.getMagnitude(0, auditionFrames) > 0.01f,
           "Could not read non-silent stereo audio for the playback comparison");
    cueTracks(playback, audition, auditionStart);
    expect(playback.start(ProjectPlayback::Mode::audition), "Could not play the recorded arrangement");
    const auto played = render(auditionFrames);
    for (int frame = 0; frame < auditionFrames; ++frame)
        expect(std::abs(played.getSample(0, frame) - savedMix.getSample(0, frame)) < 0.00001f
               && std::abs(played.getSample(1, frame) - savedMix.getSample(1, frame)) < 0.00001f,
               "Arrangement playback mixed a live input into the saved audio");
    playback.stop();
    assertSamples(render(512), 511, left, inputTwo);

    cueTracks(playback, project, 0);
    expect(playback.start(ProjectPlayback::Mode::overdub), "Could not start the monitor overdub");
    Recorder::StartOptions options;
    options.projectOverdub = true;
    options.saveProcessed = false;
    options.saveMicrophone = true;
    options.monoDryInput = 0;
    options.projectFrameLimit = 128;
    const auto takes = project.folder.getChildFile("Monitor takes");
    expect(takes.createDirectory().wasOk() && recorder.start(takes, options), "Could not arm capture with monitoring");
    waitFor([&] { return recorder.state() == Recorder::State::recording; }, "Monitor overdub writer did not start");
    assertSamples(render(128), 127, left, inputTwo);
    waitFor([&] { return recorder.state() == Recorder::State::saved; }, "Monitor overdub was not saved");
    const auto result = recorder.latestTake();
    expect(result && result->frames == 128, "Monitoring changed the number of captured frames");
    auto dry = AudioFilePlayer::openReader(result->dryFile());
    auto microphone = AudioFilePlayer::openReader(result->microphoneFile());
    juce::AudioBuffer<float> source(1, 128);
    expect(dry && dry->read(&source, 0, 128, 0, true, false)
           && std::abs(source.getSample(0, 127) - inputOne) < 0.00001f,
           "The dry recording included the monitor fader");
    expect(microphone && microphone->read(&source, 0, 128, 0, true, false)
           && std::abs(source.getSample(0, 127) - inputTwo) < 0.00001f,
           "The second input recording was changed by the monitor route");
    playback.stop();

    processor.setMonitorMuted(true);
    assertSamples(render(512), 511, 0.0f, 0.0f);
    processor.releaseResources();
}

/// Cover the main recording workflow with an independent second rig, raw input, and linked take edits.
void dualRigRecording(const juce::File& base)
{
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    Processor processor;
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    auto layout = processor.getBusesLayout();
    layout.inputBuses.set(0, juce::AudioChannelSet::discreteChannels(3));
    expect(processor.setBusesLayout(layout), "Could not set up three inputs for the dual rig test");
    processor.prepareToPlay(rate, 128);
    processor.setMonitorMuted(false);
    auto& playback = *processor.standaloneProjectPlayback();
    auto& recorder = *processor.standaloneRecorder();
    RecordingProject project;
    project.name = "Dual rig float take";
    project.folder = base.getChildFile(project.name);
    project.captureBits = 32;
    project.captureRigDI = false;
    const auto folder = project.folder.getChildFile("takes");
    expect(folder.createDirectory().wasOk(), "Could not create dual rig test folder");
    for (const auto [role, name] : { std::pair { ProjectTrackRole::guitar, "Guitar" },
                                   std::pair { ProjectTrackRole::bass, "Bass" },
                                   std::pair { ProjectTrackRole::inputOne, "Mic" } })
    {
        ProjectTrack track;
        track.role = role;
        track.name = name;
        track.inputFirst = static_cast<int>(project.tracks.size());
        project.tracks.push_back(std::move(track));
    }
    processor.setRigBypassed(true);
    const auto bass = processor.snapshotReampRig();
    auto second = std::make_shared<PreparedRecordingRig>(bass, rate);
    playback.setSecondaryRig(second);
    playback.setInputMonitor(project.inputMonitorMix(std::array { 0, 1, 2 }));
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> block(3, 128);
    const auto render = [&](float guitar, float bassInput, float mic)
    {
        juce::FloatVectorOperations::fill(block.getWritePointer(0), guitar, block.getNumSamples());
        juce::FloatVectorOperations::fill(block.getWritePointer(1), bassInput, block.getNumSamples());
        juce::FloatVectorOperations::fill(block.getWritePointer(2), mic, block.getNumSamples());
        processor.processBlockBypassed(block, midi);
    };
    for (int i = 0; i < 8; ++i)
        render(0.25f, -0.125f, 0.5f);
    expect(std::abs(block.getSample(0, 127) - 0.125f) < 0.00001f && std::abs(block.getSample(1, 127) - 0.125f) < 0.00001f,
           "Two independent rigs did not reach the stopped monitor, or the raw input leaked into it");
    for (int i = 0; i < 8; ++i)
        render(0.0f, 0.0f, 0.0f);

    constexpr int frames = 2048;
    ProjectRecording placement;
    placement.projectId = project.id;
    placement.primaryTrack = project.tracks[0].id;
    placement.additionalTracks = { project.tracks[1].id, project.tracks[2].id };
    placement.sampleRate = rate;
    placement.dual = true;
    placement.saveDry = false;
    placement.secondRigStem = 0;
    Recorder::StartOptions options;
    options.projectInput = project.tracks[0].inputRange();
    options.additionalInputs = { project.tracks[1].inputRange(), project.tracks[2].inputRange() };
    options.alignProcessed = true;
    options.secondRig = second;
    const auto drain = [&]
    {
        for (int i = 0; i < std::max(processor.getLatencySamples(), second->latency()); i += block.getNumSamples())
            render(0.0f, 0.0f, 0.0f);
    };
    options.secondRigStem = 0;
    processor.getStateInformation(options.secondRigState);
    options.projectOverdub = true;
    options.projectFrameLimit = frames;
    options.projectJournal = placement.serialize();
    options.saveDry = project.captureRigDI;
    options.bitsPerSample = project.captureBits;
    cueTracks(playback, project, 0, {}, frames);
    expect(playback.start(ProjectPlayback::Mode::overdub) && recorder.start(folder, options), "Could not start both rigs");
    waitFor([&] { return recorder.state() == Recorder::State::recording; }, "Dual rig writer did not begin capture");
    for (int offset = 0; offset < frames; offset += block.getNumSamples())
        render(0.25f, -0.125f, 1.25f);
    drain();
    waitFor([&] { return recorder.state() == Recorder::State::saved; }, "Dual rig writer did not save the capture");
    playback.stop();
    playback.setSecondaryRig({});
    const auto take = recorder.latestTake().value();
    expect(take.frames == frames && !take.hasDry && take.hasProcessed && take.hasSecondRig && !take.additionalInputs[0]
           && take.additionalInputs[1] && take.secondRigSnapshot().existsAsFile(), "Processed-only capture saved the wrong stems");
    const auto verifyStem = [&](const juce::File& file, float value)
    {
        const auto reader = AudioFilePlayer::openReader(file);
        juce::AudioBuffer<float> read(2, 1);
        expect(reader && reader->bitsPerSample == 32 && reader->usesFloatingPointData
               && reader->lengthInSamples == frames && reader->read(&read, 0, 1, frames - 1, true, reader->numChannels == 2)
               && std::abs(read.getSample(0, 0) - value) < 0.00001f, "Captured stem format or input routing changed");
    };
    verifyStem(take.wetFile(), 0.25f);
    verifyStem(take.secondRigFile(), -0.125f);
    verifyStem(take.additionalInputFile(1), 1.25f);
    RecordingWaveform::Preview peaks;
    recorder.copyWaveformTo(peaks);
    expect(peaks.frames == frames && peaks.bins.back().processed.maximum == 0.25f
           && peaks.bins.back().secondRig.minimum == -0.125f && peaks.bins.back().additional[1].maximum == 1.25f,
           "Live waveform peaks did not use their own recorded lanes");

    expect(placeProjectRecording(project, placement, take).wasOk(), "Could not place the dual rig take");
    expect(project.tracks[0].clips.front().offset == placement.wetLatency
           && project.tracks[1].clips.front().offset == placement.secondRigLatency
           && project.tracks[2].clips.front().offset == 0, "Independent rig latency was not applied to the placed take");
    for (const auto& track : project.tracks)
        expect(track.clips.front().length == frames, "Rig drain shortened an aligned track");
    expect(project.renameTake(placement.id, "Duet"), "Could not rename every linked stem");
    for (const auto& track : project.tracks)
        expect(track.clips.front().name.startsWith("Duet |"), "Renaming missed a linked lane");
    const auto copy = project.duplicateTake(placement.id);
    expect(copy.isNotEmpty(), "Could not duplicate the linked take");
    for (const auto& track : project.tracks)
        expect(track.clips.size() == 2 && track.clips.back().take == copy && track.clips.back().asset == track.clips.front().asset
               && track.clips.back().start == frames, "Linked copy did not share sources or retain cross-track placement");
    expect(project.removeTake(placement.id) && project.save().wasOk(), "Could not save removal of an entire linked take");
    RecordingProject restored;
    expect(RecordingProject::load(project.folder.getChildFile("project.json"), restored).wasOk()
           && restored.captureBits == 32 && !restored.captureRigDI && restored.discardedTakes.contains(placement.id)
           && findProjectRecoveries(restored).empty() && take.wetFile().existsAsFile(),
           "Reopening restored a removed take or lost the capture settings or source files");

    const auto portable = base.getChildFile("Portable dual rig take");
    const auto packaged = exportPortableProject(restored, portable, false);
    expect(packaged.wasOk() && portable.getChildFile(restored.tracks[1].rig).existsAsFile()
           && portable.getChildFile(restored.tracks[1].clips.front().asset).existsAsFile(),
           "The portable project omitted the second captured rig. " + packaged.getErrorMessage());

    restored.captureRigDI = true;
    placement.id = juce::Uuid().toString();
    placement.start = frames * 2;
    placement.saveDry = true;
    options.saveDry = true;
    options.projectJournal = placement.serialize();
    cueTracks(playback, restored, placement.start, {}, placement.start + frames);
    expect(playback.start(ProjectPlayback::Mode::overdub) && recorder.start(folder, options), "Could not record both rig DIs");
    waitFor([&] { return recorder.state() == Recorder::State::recording; }, "Writer did not open both DI stems");
    for (int offset = 0; offset < frames; offset += block.getNumSamples())
        render(0.25f, -0.125f, 0.375f);
    drain();
    waitFor([&] { return recorder.state() == Recorder::State::saved; }, "Both rig DIs were not saved");
    const auto interrupted = recorder.latestTake().value();
    expect(interrupted.hasDry && interrupted.additionalInputs[0] && interrupted.hasSecondRig
           && interrupted.secondRigFile().moveFileTo(interrupted.secondRigFile(true)), "Could not prepare a dual rig checkpoint");
    auto recoveries = findProjectRecoveries(restored);
    juce::String warning;
    const auto recovered = recoveries.size() == 1 ? recoverProjectRecording(restored, recoveries.front(), warning)
        : juce::Result::fail("The take journal was not found exactly once.");
    expect(recovered.wasOk() && warning.isEmpty() && restored.tracks.size() == 5
           && restored.tracks[3].mute && restored.tracks[4].mute
           && restored.tracks[0].linkedTrack == restored.tracks[3].id
           && restored.tracks[1].linkedTrack == restored.tracks[4].id
           && interrupted.secondRigFile(true).existsAsFile(), "Could not recover both linked DIs and the second processed checkpoint. "
               + recovered.getErrorMessage());

    // Test both directions because the primary and secondary DIs use different writer paths.
    for (const auto captureFirst : { false, true })
    {
        restored.tracks[0].captureRigDI = captureFirst;
        restored.tracks[1].captureRigDI = !captureFirst;
        expect(restored.save().wasOk()
               && RecordingProject::load(restored.folder.getChildFile("project.json"), restored).wasOk()
               && restored.tracks[0].captureRigDI == std::optional { captureFirst }
               && restored.tracks[1].captureRigDI == std::optional { !captureFirst }
               && restored.tracks[2].capturesDry(restored.captureRigDI),
               "The project did not preserve independent rig capture modes");
        placement.id = juce::Uuid().toString();
        placement.start += frames;
        placement.saveDry = options.saveDry = restored.tracks[0].capturesDry(restored.captureRigDI);
        placement.saveSecondDry = options.saveSecondDry = restored.tracks[1].capturesDry(restored.captureRigDI);
        options.projectJournal = placement.serialize();
        cueTracks(playback, restored, placement.start, {}, placement.start + frames);
        expect(playback.start(ProjectPlayback::Mode::overdub) && recorder.start(folder, options),
               "Could not start a mixed-mode take");
        waitFor([&] { return recorder.state() == Recorder::State::recording; }, "Mixed-mode writer did not start");
        for (int offset = 0; offset < frames; offset += block.getNumSamples())
            render(0.25f, -0.125f, 0.375f);
        drain();
        waitFor([&] { return recorder.state() == Recorder::State::saved; }, "Mixed-mode capture was not saved");
        playback.stop();
        const auto mixed = recorder.latestTake().value();
        expect(mixed.hasDry == captureFirst && mixed.additionalInputs[0] != captureFirst
               && mixed.hasProcessed && mixed.hasSecondRig && mixed.additionalInputs[1],
               "A track's capture mode changed another track's stems");

        auto candidates = findProjectRecoveries(restored);
        warning.clear();
        expect(candidates.size() == 1 && recoverProjectRecording(restored, candidates.front(), warning).wasOk()
               && warning.isEmpty(), "Recovery expected a DI that was disabled for this take");
        expect(restored.tracks[captureFirst ? 3 : 4].clips.back().take == placement.id
               && restored.tracks[captureFirst ? 4 : 3].clips.back().take != placement.id,
               "Recovery placed the recorded DI on the wrong linked track");
    }
    // Lose the stream on a loop boundary with different rig delays. The two cursor
    // positions must survive recovery independently and the complete pass should play.
    constexpr int passFrames = 3072, firstDelay = 137;
    placement.id = juce::Uuid().toString();
    placement.start += frames;
    placement.loopFrames = passFrames;
    placement.saveDry = options.saveDry = true;
    placement.saveSecondDry = options.saveSecondDry = true;
    options.projectJournal = placement.serialize();
    options.projectFrameLimit = 0;
    expect(recorder.start(folder, options), "Cannot start two-rig device loss test");
    waitFor([&] { return recorder.state() == Recorder::State::recording; }, "Two-rig writer did not start");
    for (int i = 0; i < 2 * passFrames; i += block.getNumSamples())
    {
        block.clear();
        const auto span = recorder.beginBlock(block);
        expect(recorder.renderSecondRig(block, span) != nullptr, "Second rig did not render");
        std::ranges::fill(recorder.inputGainTap().latency, firstDelay);
        recorder.endBlock(block);
        recorder.endProjectBlock(true);
    }
    recorder.deviceStopped();
    waitFor([&] { return recorder.state() == Recorder::State::saved; }, "Interrupted rig pair did not finalize");
    const auto lost = recorder.latestTake().value();
    expect(lost.rigFrames && lost.rigFrames->primary == 2 * passFrames - firstDelay
           && lost.rigFrames->secondary == 2 * passFrames - second->latency(), "Rig ends were combined after loss");
    const auto candidates = findProjectRecoveries(restored);
    expect(candidates.size() == 1 && recoverProjectRecording(restored, candidates.front(), warning).wasOk()
           && restored.tracks[0].clips.back().length == passFrames - firstDelay
           && restored.tracks[1].clips.back().length == passFrames - second->latency()
           && restored.tracks[3].clips.back().length == passFrames && restored.tracks[4].clips.back().length == passFrames
           && restored.activePasses.at(placement.id) == 1, "Recovery selected or extended a truncated rig pass");
    processor.releaseResources();
}

/// Check input timestamps across pause, FIFO wrap, mid-block delay changes and the last input sample.
void alignedInputClock(const juce::File& base)
{
    Recorder recorder;
    recorder.prepare(rate, 1, 2);
    Recorder::StartOptions options;
    options.alignProcessed = true;
    options.bitsPerSample = 32;
    expect(recorder.start(base, options), "Could not arm aligned capture");
    waitFor([&] { return recorder.state() == Recorder::State::recording; }, "Aligned capture did not begin");
    constexpr int size = 347, blocks = 310;
    juce::AudioBuffer<float> input(2, size);
    std::vector<float> reference;
    int clock = 0;
    const auto signal = [](int frame) { return static_cast<float>((frame % 127) + 1) / 128.0f; };
    const auto callback = [&](bool recording)
    {
        for (int i = 0; i < size; ++i)
        {
            input.setSample(0, i, signal(clock + i));
            if (recording)
                reference.push_back(input.getSample(0, i));
        }
        recorder.beginBlock(input);
        auto trace = recorder.inputGainTap().latency;
        for (int i = 0; i < static_cast<int>(trace.size()); ++i)
        {
            const auto frame = clock + i;
            const int delay = frame >= 30123 && frame < 70009 ? 605 : 280;
            trace[static_cast<std::size_t>(i)] = delay;
            for (int channel = 0; channel < 2; ++channel)
                input.setSample(channel, i, signal(frame - delay));
        }
        recorder.endBlock(input);
        clock += size;
    };
    for (int block = 0; block < blocks; ++block)
    {
        if (block == 100)
        {
            recorder.togglePause();
            callback(false);
            recorder.togglePause();
        }
        callback(true);
        if (block % 40 == 0)
            std::this_thread::sleep_for(5ms);
    }
    recorder.stop();
    callback(false);
    waitFor([&] { return recorder.state() == Recorder::State::saved; }, "Aligned capture did not finish");
    const auto take = recorder.latestTake().value();
    expect(recorder.notice().contains("bridges") && take.frames == size * blocks, "Delay transition lost input frames");
    for (const auto& file : { take.dryFile(), take.wetFile() })
    {
        const auto reader = AudioFilePlayer::openReader(file);
        juce::AudioBuffer<float> audio(2, size * blocks);
        expect(reader && reader->lengthInSamples == take.frames && reader->read(&audio, 0, size * blocks, 0, true, true),
               "Aligned WAV length changed");
        for (int i = 0; i < size * blocks; ++i)
            expect(audio.getSample(0, i) == reference[static_cast<std::size_t>(i)], "Rig alignment shifted an input sample");
    }
}

/// Stop inside the second callback without any UI ticks. Reopen the original WAV and
/// manifest to catch both discarded source tails and a second application of the offset.
void arrangementBoundary(const juce::File& root)
{
    constexpr auto end = std::int64_t(rate) * RecordingProject::maximumSeconds;
    for (const int offset : { -43, 0, 43 })
    {
        RecordingProject song;
        song.name = "Boundary " + juce::String(offset);
        song.folder = root.getChildFile(song.name);
        song.sampleRate = rate;
        song.recordingOffset = offset;
        auto& lane = song.tracks.emplace_back();
        lane.name = "Input";
        lane.role = ProjectTrackRole::inputOne;
        const auto folder = song.folder.getChildFile("takes");
        expect(folder.createDirectory().wasOk(), "Cannot create boundary fixture");

        ProjectRecording placement;
        placement.projectId = song.id;
        placement.primaryTrack = lane.id;
        placement.sampleRate = rate;
        placement.start = end - 237;
        placement.offset = offset;
        Recorder recorder;
        recorder.prepare(rate, 1, 2);
        Recorder::StartOptions options;
        options.projectOverdub = true;
        options.saveProcessed = false;
        options.projectInput = RecorderInputRange { 0, 1 };
        options.projectFrameLimit = placement.captureFrameLimit(song, 1);
        options.projectJournal = placement.serialize();
        const int frames = offset > 0 ? 194 : 237;
        expect(options.projectFrameLimit == frames && recorder.start(folder, options), "Wrong arrangement stop boundary");
        waitFor([&] { return recorder.state() == Recorder::State::recording; }, "Boundary take did not open");
        juce::AudioBuffer<float> block(2, 128);
        block.clear();
        block.setSample(0, frames - 129, 0.25f);
        for (const int expected : { 128, frames - 128 })
        {
            const auto capture = recorder.beginBlock(block);
            recorder.endBlock(block);
            recorder.endProjectBlock(true);
            expect(capture.projectFrames == expected, "Callback crossed the project boundary");
        }
        waitFor([&] { return !Recorder::busy(recorder.state()); }, "Boundary take did not stop automatically");
        const auto take = recorder.latestTake();
        expect(take && take->frames == frames && recorder.notice().contains("project recording boundary"), recorder.notice());
        const auto reader = AudioFilePlayer::openReader(take->dryFile());
        expect(reader && reader->lengthInSamples == frames && reader->read(&block, 0, 1, frames - 1, true, false)
               && block.getSample(0, 0) == 0.25f, "Final source sample was lost or padded");
        expect(placeProjectRecording(song, placement, *take).wasOk() && song.save().wasOk()
               && RecordingProject::load(song.folder.getChildFile("project.json"), song).wasOk(), "Cannot reopen boundary take");
        const auto& clip = song.tracks.front().clips.at(0);
        expect(clip.start == placement.start + offset && clip.offset == 0 && clip.length == frames
               && song.end() == end + std::min(0, offset), "Placement shifted or shortened a boundary take");
    }

    RecordingProject song;
    song.sampleRate = rate;
    ProjectRecording placement;
    placement.sampleRate = rate;
    placement.start = end - 43;
    placement.offset = 43;
    expect(placement.captureFrameLimit(song, 1) == 0, "Accepted an offset beyond the timeline");
    placement.start = 0;
    placement.loopFrames = rate / 10;
    placement.offset = -rate / 10;
    expect(placement.captureFrameLimit(song, 2) == 0, "Accepted loop passes entirely before zero");
    ++placement.offset;
    expect(placement.captureFrameLimit(song, 2) == 2 * placement.loopFrames, "Offset changed the loop clock");
    placement.loopFrames = 0;
    placement.start = rate;
    placement.punch = song.loop = { rate, rate + rate / 10 };
    for (const int sign : { -1, 1 })
    {
        placement.offset = sign * (rate / 10);
        expect(placement.captureFrameLimit(song, 1) == 0, "Accepted a source touching only a punch endpoint");
        placement.offset -= sign;
        expect(placement.captureFrameLimit(song, 1) == rate / 10, "Rejected a one-frame punch intersection");
    }
    song.punchPreRoll.seconds = song.punchPostRoll.seconds = 1;
    placement.start = song.punchPreRollStart();
    placement.offset = rate;
    expect(placement.captureFrameLimit(song, 1) == 2 * rate + rate / 10, "Punch offset discarded roll handles");
}

/// Drive the real FIFO with a known rig delay, a distinct second input and monitor-only playback.
void punchReplacement(const RecordingProject& fixture, int blockSize)
{
    auto project = fixture;
    project.id = juce::Uuid().toString();
    project.folder = fixture.folder.getSiblingFile("Punch " + juce::String(blockSize));
    expect(fixture.folder.copyDirectoryTo(project.folder), "Cannot copy punch fixture");
    project.tracks[0].role = ProjectTrackRole::guitar;
    project.tracks[0].monitorInput = true;
    project.tracks.push_back({});
    project.tracks.back().name = "Vocal";
    project.tracks.back().role = ProjectTrackRole::inputTwo;
    project.loop = { 1003, 9017 };
    project.punchPostRoll.bars = 1;
    project.tracks.back().monitorInput = true;
    project.tracks.back().monitorDuringPlayback = true;
    ProjectRecording placement;
    placement.projectId = project.id;
    placement.primaryTrack = project.tracks.front().id;
    placement.sampleRate = rate;
    placement.dual = true;
    placement.additionalTracks.push_back(project.tracks.back().id);
    placement.punch = project.loop;
    auto cue = project;
    expect(cue.maskRange(0, project.loop).wasOk(), "Could not prepare punch monitor");
    ProjectPlayback playback;
    auto silent = cue;
    silent.masterMute = true;
    cueTracks(playback, silent, 0);
    playback.prepareInputMonitor(rate, blockSize);
    auto direct = project;
    direct.tracks[0].monitorInput = false;
    auto route = direct.inputMonitorMix(std::array { 0 });
    route.punch = project.loop;
    route.countIn = { 0, 1003 };
    playback.setInputMonitor(route);
    Metronome disabled;
    disabled.prepare(rate);
    disabled.setEnabled(false);
    expect(playback.start(ProjectPlayback::Mode::overdub), "Cannot start overlapping count-in");
    juce::AudioBuffer<float> probe(2, blockSize);
    float peak = 0;
    for (int start = 0; start < 2048; start += blockSize)
    {
        for (int ch = 0; ch < 2; ++ch)
            std::fill_n(probe.getWritePointer(ch), blockSize, 0.25f);
        playback.stageInputMonitor(probe, 2, false);
        expect(playback.mixInputMonitor(probe, true), "Off lost the project route");
        if (start >= 480)
            expect(probe.getMagnitude(0, blockSize) == 0, "Hardware direct leaked into the cue");
        probe.clear();
        expect(playback.mix(probe, 0, blockSize, ProjectPlayback::Mode::overdub, &disabled) == ProjectPlayback::Mix::rendered,
               "Count-in stalled the project clock");
        peak = std::max(peak, probe.getMagnitude(0, blockSize));
        for (int i = 0; i < blockSize; ++i)
            if (start + i >= 1003)
                expect(probe.getSample(0, i) == 0, "Count-in crossed into the punch");
    }
    expect(peak > 0 && !disabled.isEnabled(), "Missing count-in or changed metronome state");
    cueTracks(playback, cue, 0);
    playback.prepareInputMonitor(rate, blockSize);
    auto monitor = project.inputMonitorMix(std::array { 0, 2 });
    monitor.punch = project.loop;
    playback.setInputMonitor(monitor);
    expect(playback.start(ProjectPlayback::Mode::overdub), "Could not start punch backing");
    Recorder recorder;
    recorder.prepare(rate, 2, 2);
    Recorder::StartOptions options;
    options.alignProcessed = options.projectOverdub = true;
    options.bitsPerSample = 32;
    options.projectInput = RecorderInputRange { 0, 1 };
    options.additionalInputs.push_back({ 1, 1 });
    options.projectFrameLimit = 10007;
    options.projectJournal = placement.serialize();
    const auto folder = project.folder.getChildFile("takes");
    expect(folder.createDirectory().wasOk() && recorder.start(folder, options), "Could not start replacement");
    waitFor([&] { return recorder.state() == Recorder::State::recording; }, "Punch writer did not open");
    Metronome click;
    click.prepare(rate);
    click.setEnabled(true);
    constexpr int delay = 137;
    const auto impulse = [](int frame) { return frame == 1003 || frame == 9016 || frame == 10006 ? 0.25f : 0.0f; };
    juce::AudioBuffer<float> audio(2, blockSize);
    for (int start = 0; start < options.projectFrameLimit + delay; start += blockSize)
    {
        for (int i = 0; i < blockSize; ++i)
        {
            audio.setSample(0, i, impulse(start + i));
            audio.setSample(1, i, start + i == 2111 ? -0.5f : 0.0f);
        }
        const auto block = recorder.beginBlock(audio);
        std::ranges::fill(recorder.inputGainTap().latency, delay);
        for (int i = 0; i < blockSize; ++i)
            for (int ch = 0; ch < 2; ++ch)
                audio.setSample(ch, i, impulse(start + i - delay));
        recorder.endBlock(audio);
        // Probe the monitor path only after the writer has accepted the raw and rig samples.
        for (int i = 0; i < blockSize; ++i)
            audio.setSample(1, i, 0.5f);
        playback.stageInputMonitor(audio, 2, false);
        for (int i = 0; i < blockSize; ++i)
            audio.setSample(0, i, 0.25f);
        expect(playback.mixInputMonitor(audio, true), "Missing armed monitor");
        for (int i = 0; i < blockSize && start + i < 10007; ++i)
        {
            if (start + i < 480)
                continue;
            const bool inside = start + i >= 1003 && start + i < 9017;
            const auto expected = 0.5f * monitor.gains[ProjectInputMonitorMix::inputTwo][0]
                + (inside ? 0.25f * monitor.gains[ProjectInputMonitorMix::rig][0] : 0.0f);
            expect(std::abs(audio.getSample(0, i) - expected) < 1e-6f, "Auto or On monitor crossed a punch boundary");
        }
        const auto result = playback.mix(audio, 0, block.projectFrames, ProjectPlayback::Mode::overdub, &click);
        if (block.projectFrames || block.drainsProject)
            recorder.endProjectBlock(result == ProjectPlayback::Mix::rendered);
    }
    waitFor([&] { return recorder.state() == Recorder::State::saved; }, "Punch failed to drain");
    const auto take = recorder.latestTake().value();
    expect(take.frames == options.projectFrameLimit && recorder.diskMinutesRemaining() >= 0, "Wrong WAV length or unknown disk capacity");
    for (const auto& file : { take.wetFile(), take.dryFile(), take.additionalInputFile(0) })
    {
        auto reader = AudioFilePlayer::openReader(file);
        juce::AudioBuffer<float> check(2, options.projectFrameLimit);
        expect(reader && reader->lengthInSamples == take.frames && reader->read(&check, 0, options.projectFrameLimit, 0, true, true),
               "Invalid punch WAV");
        for (int i = 0; i < take.frames; ++i)
            expect(check.getSample(0, i) == (file == take.additionalInputFile(0) ? (i == 2111 ? -0.5f : 0.0f) : impulse(i)),
                   "Input bleed, click leakage or incorrect 137-frame compensation");
    }
    auto original = project;
    auto old = mix(project);
    const auto found = findProjectRecoveries(project);
    expect(found.size() == 1 && found.front().recording.punch == placement.punch, "Punch journal lost the selection");
    expect(placeProjectRecording(project, placement, take).wasOk() && project.save().wasOk()
        && RecordingProject::load(project.folder.getChildFile("project.json"), project).wasOk(), "Cannot reopen punch");
    expect(project.tracks.back().mute && project.tracks[2].monitorDuringPlayback && project.punchPostRoll.bars == 1,
           "Monitor, roll or DI state changed on reload");
    for (const auto& track : project.tracks)
        if (track.role != ProjectTrackRole::backing)
        {
            const auto& clip = track.clips.back();
            expect(clip.start == 1003 && clip.offset == 1003 && clip.length == 8014, "Punch lost hidden handles or changed boundaries");
        }
    juce::AudioBuffer<float> before(2, 10007), after(2, 10007);
    expect(old->read(&before, 0, 10007, 0, true, true) && mix(project)->read(&after, 0, 10007, 0, true, true), "Cannot audition punch");
    for (int i = 0; i < 10007; ++i)
        if (i < 1003 || i >= 9017)
            expect(before.getSample(0, i) == after.getSample(0, i), "Punch changed surrounding audio");
        else if (i != 2111)
            expect(after.getSample(0, i) == impulse(i), "Punch doubled the old take");

    // Compare an opt-in 5 ms punch to the same hard edit, including both sides of
    // each boundary. Only clip envelopes may change, never the source WAVs.
    auto faded = original;
    placement.punchFadeMs = faded.punchFadeMs = 5;
    const auto manifest = faded.folder.getChildFile("project.json");
    expect(placeProjectRecording(faded, placement, take).wasOk() && faded.save().wasOk()
           && RecordingProject::load(manifest, faded).wasOk() && faded.punchFadeMs == 5, "Lost punch fade on reopen");
    constexpr int last = rate / 200 - 1;
    for (const auto lane : { 0, 2, 3 })
    {
        const auto& clip = faded.tracks[lane].clips.back();
        expect(clip.fadeIn == last && clip.fadeOut == last && clip.offset == 1003 && clip.length == 8014,
               "Linked punch fades lost alignment or handles");
    }
    juce::AudioBuffer<float> blended(2, 10007);
    expect(mix(faded)->read(&blended, 0, 10007, 0, true, true), "Cannot read faded punch");
    for (int i = 0; i < 10007; ++i)
    {
        const auto edge = std::min(i - 1003, 9016 - i);
        const auto gain = std::clamp(float(edge) / last, 0.0f, 1.0f);
        const auto expected = before.getSample(0, i) * (1.0f - gain) + after.getSample(0, i) * gain;
        expect(edge < 0 ? blended.getSample(0, i) == before.getSample(0, i)
                        : std::abs(blended.getSample(0, i) - expected) < 1.0e-6f, "Incorrect punch crossfade");
    }
    auto shortSource = original;
    auto& outgoing = shortSource.tracks.front().clips.front();
    outgoing.length = placement.punch.start - outgoing.start + 31;
    expect(placeProjectRecording(shortSource, placement, take).wasOk(), "Cannot punch across a short source");
    const auto& edges = shortSource.tracks.front().clips;
    expect(edges.front().fadeOut == 30 && edges.back().fadeIn == 30 && edges.back().fadeOut == last,
           "Mismatched fades on a short original clip caused a gain dip");
    std::vector<RecordingProject> undo { original }, redo;
    expect(faded.restoreEdit(undo, redo).wasOk() && faded.tracks.front().clips == original.tracks.front().clips,
           "Undo lost the performance before the punch");
}

/// A rejected overdub can finish an earlier input, but its new frames must never reach disk.
void interruptedAlignedOverdub(const juce::File& base)
{
    Recorder recorder;
    recorder.prepare(rate, 1, 2);
    Recorder::StartOptions options;
    options.projectOverdub = options.alignProcessed = true;
    options.bitsPerSample = 32;
    expect(recorder.start(base, options), "Could not arm interrupted overdub");
    waitFor([&] { return recorder.state() == Recorder::State::recording; }, "Interrupted overdub did not start");
    constexpr int size = 512, delay = 280;
    juce::AudioBuffer<float> block(2, size);
    for (int pass = 0; pass < 2; ++pass)
    {
        block.clear();
        recorder.beginBlock(block);
        std::ranges::fill(recorder.inputGainTap().latency, delay);
        for (int i = 0; i < size; ++i)
            block.setSample(0, i, static_cast<float>(pass * size + i - delay) / size);
        recorder.endBlock(block);
        recorder.endProjectBlock(pass == 0);
    }
    waitFor([&] { return recorder.state() == Recorder::State::saved; }, "Interrupted overdub did not finalize");
    const auto take = recorder.latestTake().value();
    const auto reader = AudioFilePlayer::openReader(take.wetFile());
    expect(recorder.notice().contains("stalled") && take.frames == size && reader && reader->lengthInSamples == size
           && reader->read(&block, 0, size, 0, true, true), "Rejected overdub frames reached the file");
    for (int i = 0; i < size; ++i)
        expect(block.getSample(0, i) == static_cast<float>(i) / size, "Interrupted overdub lost earlier output");
}

/// A device stop during post-roll preserves accepted DI and marks the unavailable wet suffix.
void deviceLossDuringDrain(const juce::File& base)
{
    Recorder recorder;
    recorder.prepare(rate, 1, 2);
    Recorder::StartOptions options;
    options.alignProcessed = true;
    options.bitsPerSample = 32;
    expect(recorder.start(base, options), "Could not arm device-loss test");
    waitFor([&] { return recorder.state() == Recorder::State::recording; }, "Device-loss recording did not start");
    constexpr int size = 512, delay = 280;
    juce::AudioBuffer<float> block(2, size);
    block.clear();
    for (int i = 0; i < size; ++i)
        block.setSample(0, i, 0.25f);
    recorder.beginBlock(block);
    std::ranges::fill(recorder.inputGainTap().latency, delay);
    recorder.endBlock(block);
    recorder.stop();
    recorder.deviceStopped();
    waitFor([&] { return recorder.state() == Recorder::State::saved; }, "Device loss blocked finalization");
    const auto take = recorder.latestTake().value();
    expect(take.frames == size && recorder.notice().contains("silence"), "Missing rig audio was not reported");
    for (const auto& file : { take.dryFile(), take.wetFile() })
    {
        const auto reader = AudioFilePlayer::openReader(file);
        expect(reader && reader->lengthInSamples == size && reader->read(&block, 0, size, 0, true, true),
               "Device loss truncated a stem");
        for (int i = 0; i < size; ++i)
            expect(block.getSample(0, i) == (file == take.wetFile() && i >= size - delay ? 0.0f : 0.25f),
                   "Device loss corrupted valid audio or retained a stale sample");
    }
}

/// A failed rig drain during punch must leave the old performance audible where only DI survived.
/// Reopening the unplaced take must apply the same boundary as direct placement.
void interruptedPunch(const juce::File& base)
{
    constexpr int frames = 512, delay = 280, start = 1003, valid = frames - delay;
    RecordingProject project;
    project.name = "Interrupted punch";
    project.folder = base.getChildFile(project.name);
    const auto takes = project.folder.getChildFile("takes");
    expect(takes.createDirectory().wasOk() && project.folder.getChildFile("audio").createDirectory().wasOk(),
           "Cannot stage interrupted punch");
    fixture(project.folder.getChildFile("audio/Original.wav"), rate, 1, 3000);
    ProjectTrack guitar;
    guitar.role = ProjectTrackRole::guitar;
    guitar.name = "Lead";
    auto& original = guitar.clips.emplace_back();
    original.asset = "audio/Original.wav";
    original.name = "Original";
    original.length = 3000;
    project.tracks.push_back(guitar);
    const auto saved = project.save();
    expect(saved.wasOk(), saved.getErrorMessage());
    ProjectRecording placement;
    placement.projectId = project.id;
    placement.primaryTrack = guitar.id;
    placement.start = start;
    placement.punch = { start, start + frames };
    placement.sampleRate = rate;
    placement.dual = true;
    Recorder recorder;
    recorder.prepare(rate, 1, 2);
    Recorder::StartOptions options;
    options.projectJournal = placement.serialize();
    options.alignProcessed = options.projectOverdub = true;
    options.projectInput = guitar.inputRange();
    expect(recorder.start(takes, options), "Cannot arm interrupted punch");
    waitFor([&] { return recorder.state() == Recorder::State::recording; }, "Writer failed to open");
    juce::AudioBuffer<float> block(2, frames);
    block.clear();
    std::fill_n(block.getWritePointer(0), frames, 0.25f);
    recorder.beginBlock(block);
    std::ranges::fill(recorder.inputGainTap().latency, delay);
    recorder.endBlock(block);
    recorder.endProjectBlock(true);
    recorder.deviceStopped();
    waitFor([&] { return recorder.state() == Recorder::State::saved; }, "Interrupted punch did not finalize");
    const auto take = recorder.latestTake().value();
    const auto check = [&](const RecordingProject& song)
    {
        expect(song.tracks.size() == 2 && song.tracks[1].mute && song.tracks[1].clips.front().length == frames,
               "Interrupted punch discarded accepted DI");
        const auto& clips = song.tracks[0].clips;
        expect(clips.size() == 4 && clips.back().length == valid && clips[2].start == start + valid && !clips[2].mute,
               "Unrendered wet frames masked the original punch ending");
        juce::AudioBuffer<float> before(2, delay), after(2, delay);
        expect(mix(project)->read(&before, 0, delay, start + valid, true, true)
               && mix(song)->read(&after, 0, delay, start + valid, true, true), "Cannot render interrupted punch");
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < delay; ++i)
                expect(before.getSample(ch, i) == after.getSample(ch, i), "Original punch ending changed");
    };
    auto direct = project;
    expect(placeProjectRecording(direct, placement, take).wasOk(), "Cannot place interrupted punch");
    check(direct);
    auto restored = project;
    const auto recoveries = findProjectRecoveries(restored);
    juce::String warning;
    expect(recoveries.size() == 1 && recoverProjectRecording(restored, recoveries.front(), warning).wasOk()
           && warning.contains("frame 232 through 511"), "Missing processed range was lost after reopen");
    check(restored);

    auto journal = juce::JSON::parse(take.projectJournalFile());
    expect(journal.isObject() && int(journal["schema"]) == 7, "Missing interrupted capture journal");
    // A later change to the project default must not alter recovery. Only the
    // 232 verified wet samples may participate, including both 116-frame ramps.
    journal.getDynamicObject()->setProperty("punchFadeMs", 20);
    auto faded = project;
    expect(take.projectJournalFile().replaceWithText(juce::JSON::toString(journal))
           && recoverProjectRecording(faded, recoveries.front(), warning).wasOk(), "Cannot recover punch fades");
    const auto& wet = faded.tracks.front().clips.back();
    expect(wet.fadeIn == valid / 2 - 1 && wet.fadeOut == wet.fadeIn && wet.length == valid,
           "Interrupted punch faded across an unrendered tail");
    juce::AudioBuffer<float> prior(2, frames), blended(2, frames);
    expect(mix(project)->read(&prior, 0, frames, start, true, true)
           && mix(faded)->read(&blended, 0, frames, start, true, true), "Cannot render faded recovery");
    for (int i = 0; i < frames; ++i)
    {
        const auto gain = float(std::max(0, std::min(i, valid - 1 - i))) / (valid / 2 - 1);
        const auto expected = prior.getSample(0, i) * (1.0f - gain) + 0.25f * gain;
        expect(std::abs(blended.getSample(0, i) - expected) < 1.0e-6f, "Recovered punch altered the ending or mix");
    }
    journal.getDynamicObject()->setProperty("punchFadeMs", 21);
    expect(take.projectJournalFile().replaceWithText(juce::JSON::toString(journal))
           && findProjectRecoveries(project).empty(), "Out-of-range journal fade was accepted");
    journal.getDynamicObject()->removeProperty("punchFadeMs");
    journal.getDynamicObject()->setProperty("processedFrames", frames + 1);
    expect(take.projectJournalFile().replaceWithText(juce::JSON::toString(journal))
           && findProjectRecoveries(project).empty(), "Recovery trusted output beyond the accepted input range");
}

/// Compare a real rig's captured output with the live monitor and neutral arrangement playback.
void processedTonePlayback(const juce::File& base)
{
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    Processor processor;
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    expect(processor.selectFactoryPreset(0), "Could not load the fixture's factory rig");
    processor.setMonitorMuted(false);
    constexpr int blockSize = 512, frames = 4096;
    processor.prepareToPlay(rate, blockSize);
    auto& recorder = *processor.standaloneRecorder();
    auto& playback = *processor.standaloneProjectPlayback();

    RecordingProject project;
    project.name = "Processed Tone";
    project.folder = base.getChildFile(project.name);
    const auto takes = project.folder.getChildFile("takes");
    expect(takes.createDirectory().wasOk(), "Could not create the processed tone fixture");
    ProjectTrack guitar;
    guitar.name = "Guitar";
    guitar.role = ProjectTrackRole::guitar;
    project.tracks.push_back(guitar);
    playback.setInputMonitor(project.inputMonitorMix(std::array { 0 }));

    const auto delay = processor.getLatencySamples();
    juce::AudioBuffer<float> block(2, blockSize), live(2, frames + delay), wet(2, frames);
    juce::MidiBuffer midi;
    block.clear();
    checkedBlock(processor, block, midi);
    ProjectRecording placement;
    placement.projectId = project.id;
    placement.primaryTrack = guitar.id;
    placement.sampleRate = project.sampleRate;
    placement.dual = true;
    Recorder::StartOptions options;
    options.projectInput = guitar.inputRange();
    options.alignProcessed = true;
    options.projectOverdub = true;
    options.projectFrameLimit = frames;
    options.projectJournal = placement.serialize();
    cueTracks(playback, project, 0, {}, frames);
    expect(playback.start(ProjectPlayback::Mode::overdub) && recorder.start(takes, options),
           "Could not start the processed tone fixture");
    waitFor([&] { return recorder.state() == Recorder::State::recording; }, "Processed tone capture did not start");

    for (int offset = 0; offset < frames; offset += blockSize)
    {
        for (int i = 0; i < blockSize; ++i)
        {
            const auto phase = juce::MathConstants<double>::twoPi * 110.0 * (offset + i) / rate;
            block.setSample(0, i, static_cast<float>(0.08 * std::sin(phase) + 0.025 * std::sin(phase * 7)));
        }
        checkedBlock(processor, block, midi);
        for (int channel = 0; channel < 2; ++channel)
            live.copyFrom(channel, offset, block, channel, 0, blockSize);
    }
    for (int offset = 0; offset < delay; offset += blockSize)
    {
        block.clear();
        checkedBlock(processor, block, midi);
        for (int channel = 0; channel < 2; ++channel)
            live.copyFrom(channel, frames + offset, block, channel, 0, std::min(blockSize, delay - offset));
    }
    waitFor([&] { return recorder.state() == Recorder::State::saved; }, "Processed tone capture was not saved");
    playback.stop();
    const auto take = recorder.latestTake().value();
    const auto reader = AudioFilePlayer::openReader(take.wetFile());
    expect(take.frames == frames && reader && reader->numChannels == 2 && reader->bitsPerSample == 24
           && reader->read(&wet, 0, frames, 0, true, true), "Could not open the captured rig output");
    expect(live.getMagnitude(0, frames) > 0.01f && live.getMagnitude(0, frames) < 0.98f,
           "The fixture needs an audible rig output below full scale");
    for (int channel = 0; channel < 2; ++channel)
        for (int i = 0; i < frames; ++i)
            expect(std::abs(wet.getSample(channel, i) - live.getSample(channel, i + delay)) < 0.000001f,
                   "Processed.wav changed the monitored rig with unity track gain and no monitor mix");

    const auto placed = placeProjectRecording(project, placement, take);
    expect(placed.wasOk() && project.tracks.size() == 2, "Could not place the captured rig for playback. " + placed.getErrorMessage());
    const auto audition = [&]
    {
        cueTracks(playback, project, 0);
        expect(playback.start(ProjectPlayback::Mode::audition), "Could not start the recorded tone playback");
        block.clear();
        // Put a different signal through Studio to catch live bleed or accidental reprocessing.
        juce::FloatVectorOperations::fill(block.getWritePointer(0), 0.25f, blockSize);
        checkedBlock(processor, block, midi);
        playback.stop();
    };
    audition();
    for (int channel = 0; channel < 2; ++channel)
        for (int i = 0; i < blockSize; ++i)
            expect(std::abs(block.getSample(channel, i) - wet.getSample(channel, i)) < 0.000001f,
                   "Neutral arrangement playback changed the captured guitar after latency alignment");

    project.masterProtection.lowCutHz = 400.0f;
    audition();
    float peakDifference = 0.0f;
    for (int i = 0; i < blockSize; ++i)
        peakDifference = std::max(peakDifference, std::abs(block.getSample(0, i) - wet.getSample(0, i + placement.wetLatency)));
    expect(peakDifference > 0.005f, "Expected the arrangement master low-cut to change the recorded tone during playback");
    processor.releaseResources();
}

/// Compare one instrument lane through its real rig, frozen cache, invalidated state and restored live path.
void reversibleFreeze(const juce::File& base)
{
    Processor processor;
    RecordingProject song;
    song.name = "Freeze";
    song.folder = base.getChildFile(song.name);
    const auto source = song.folder.getChildFile("audio/Idea.wav");
    const auto rig = song.folder.getChildFile("takes/Live/Rig.ct");
    expect(source.getParentDirectory().createDirectory().wasOk() && rig.getParentDirectory().createDirectory().wasOk(),
           "Cannot prepare freeze session");
    fixture(source, rate, 1, rate);
    juce::MemoryBlock state;
    processor.getStateInformation(state);
    expect(rig.replaceWithData(state.getData(), state.getSize()), "Cannot save freeze rig");
    ProjectTrack lane;
    lane.name = "DI through Studio";
    lane.role = ProjectTrackRole::reamped;
    lane.rig = "takes/Live/Rig.ct";
    lane.rigPlayback = true;
    lane.automation.send = 0.2f;
    lane.clips.emplace_back().asset = "audio/Idea.wav";
    lane.clips.front().offset = 137;
    lane.clips.front().length = 12001;
    song.tracks.push_back(lane);
    const auto decode = [&](const juce::MemoryBlock& data) -> std::shared_ptr<ReampRig>
    {
        if (auto snapshot = processor.decodeReampRig(data))
            return std::make_shared<ReampRig>(std::move(*snapshot));
        return {};
    };
    song.decodeRig = decode;
    auto status = juce::Result::ok();
    const int length = 12001 + rate * 4;
    const auto render = [&](juce::AudioBuffer<float>& target)
    {
        auto reader = openProjectMix(song, status);
        expect(reader && reader->lengthInSamples == length && reader->read(&target, 0, length, 0, true, true),
               "Rig read failed: " + status.getErrorMessage());
    };
    juce::AudioBuffer<float> live(2, length), cached(2, length);
    render(live);
    expect(live.getMagnitude(0, length) > 1e-5f, "Empty live rig");
    const auto frozen = freezeProjectRig(song, 0);
    expect(frozen.wasOk() && song.save().wasOk() && RecordingProject::load(song.folder.getChildFile("project.json"), song).wasOk(),
           "Cannot freeze or reopen lane: " + frozen.getErrorMessage());
    song.decodeRig = decode;
    render(cached);
    const auto compare = [&]
    {
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < length; ++i)
                expect(std::abs(cached.getSample(ch, i) - live.getSample(ch, i)) < 1e-6f, "Freeze changed playback");
    };
    compare();
    auto& track = song.tracks.front();
    track.gainDb = -6;
    render(cached);
    expect(std::abs(cached.getMagnitude(0, length) / live.getMagnitude(0, length) - juce::Decibels::decibelsToGain(-6.0f)) < 1e-4f,
           "Freeze baked the channel fader");
    track.gainDb = 0;
    track.clips.front().offset++;
    expect(!openProjectMix(song, status) && status.getErrorMessage().contains("stale"), "Ignored stale clip offset");
    track.clips.front().offset--;
    const auto cache = song.resolveAsset(track.frozenAudio);
    float progress = 0;
    const auto canceled = freezeProjectRig(song, 0, { [&] { return progress > 0.05f; }, [&](float value) { progress = value; } });
    expect(canceled.failed() && progress > 0 && cache.existsAsFile() && song.resolveAsset(track.frozenAudio) == cache
        && cache.getParentDirectory().getNumberOfChildFiles(juce::File::findFiles, "Freeze-*.wav") == 1,
        "Canceling a rebuild replaced the old freeze or left an unfinished WAV");
    auto portable = song.folder.getSiblingFile("Portable freeze");
    expect(exportPortableProject(song, portable, true).wasOk(), "Could not package the editable live source");
    RecordingProject relocated;
    expect(RecordingProject::load(portable.getChildFile("project.json"), relocated).wasOk()
        && relocated.tracks.front().rigPlayback && relocated.tracks.front().frozenAudio.isEmpty(),
           "Portable project lost its live source or depended on a disposable cache");
    relocated.decodeRig = decode;
    expect(openProjectMix(relocated, status) != nullptr, "Relocated DI and saved rig cannot play");
    expect(cache.appendText("damaged") && !openProjectMix(song, status), "Cache corruption escaped verification");
    expect(freezeProjectRig(song, 0).wasOk() && song.resolveAsset(track.frozenAudio) != cache, "Cannot rebuild stale cache");
    const auto rebuilt = song.resolveAsset(track.frozenAudio);
    expect(rebuilt.deleteFile() && !openProjectMix(song, status), "Missing cache was not detected");
    track.frozenAudio.clear();
    track.freezeKey.clear();
    render(cached);
    compare();
    expect(source.existsAsFile() && rig.existsAsFile() && song.save().wasOk(), "Unfreezing lost the DI or rig");
}

/// Profile a late seek and repeated wraps through an external NAM and IR. Count DSP preparations
/// independently of wall time so a fast machine cannot conceal repeated reconstruction of the DI.
void liveRigSeek(const juce::File& root, const juce::File& modelSource, const juce::File& cabinetSource, int seconds)
{
    Processor processor;
    RecordingProject song;
    song.name = "Model seek";
    song.folder = root.getChildFile(song.name);
    const auto model = root.getChildFile("External.nam");
    const auto cabinet = root.getChildFile("External.wav");
    const auto source = song.folder.getChildFile("audio/Performance.wav");
    const auto rig = song.folder.getChildFile("takes/Live/Rig.ct");
    expect(source.getParentDirectory().createDirectory().wasOk() && rig.getParentDirectory().createDirectory().wasOk()
           && modelSource.copyFileTo(model) && cabinetSource.copyFileTo(cabinet), "Cannot prepare external assets");
    const int length = seconds * rate;
    fixture(source, rate, 1, length + 137);
    juce::MemoryBlock state;
    processor.getStateInformation(state);
    const auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
    expect(xml != nullptr, "Cannot serialize the processor rig");
    xml->setAttribute("model", model.getFullPathName());
    xml->setAttribute("cabinet", cabinet.getFullPathName());
    juce::AudioProcessor::copyXmlToBinary(*xml, state);
    expect(rig.replaceWithData(state.getData(), state.getSize()), "Cannot write the live rig snapshot");
    auto& lane = song.tracks.emplace_back();
    lane.name = "Lead";
    lane.role = ProjectTrackRole::reamped;
    lane.rig = "takes/Live/Rig.ct";
    lane.rigPlayback = true;
    auto& clip = lane.clips.emplace_back();
    clip.asset = "audio/Performance.wav";
    clip.start = 571;
    clip.offset = 137;
    clip.length = length;
    const int start = static_cast<int>(clip.start) + length - 12000;
    constexpr int period = 6007, inside = 103;
    std::atomic<int> builds { 0 };
    song.decodeRig = [&](const juce::MemoryBlock& data) -> std::shared_ptr<ReampRig>
    {
        auto decoded = processor.decodeReampRig(data);
        if (!decoded || !decoded->primaryAmpCaptured || !decoded->primaryCabinetCustom
            || decoded->primary[index(Param::ampOn)] < 0.5f || decoded->primary[index(Param::cabOn)] < 0.5f)
            return {};
        decoded->prepareAssets = [&, prepare = decoded->prepareAssets](int sampleRate)
        {
            ++builds;
            return prepare(sampleRate);
        };
        return std::make_shared<ReampRig>(std::move(*decoded));
    };
    using Clock = std::chrono::steady_clock;
    const auto ms = [](auto first) { return std::chrono::duration<double, std::milli>(Clock::now() - first).count(); };
    auto status = juce::Result::ok();
    const auto freezeStart = Clock::now();
    status = freezeProjectRig(song, 0);
    expect(status.wasOk(), "External freeze failed: " + status.getErrorMessage());
    const auto freezeMs = ms(freezeStart);
    const auto seekStart = Clock::now();
    auto frozen = openProjectMix(song, status);
    juce::AudioBuffer<float> expected(2, period);
    expect(frozen && frozen->read(&expected, 0, period, start, true, true) && expected.getMagnitude(0, period) > 1e-6f,
           "Cannot read a non-silent frozen reference");
    const auto frozenMs = ms(seekStart);
    // Preserve the byte count and mtime to distinguish content hashing from file stamp checks.
    for (const auto& file : { model, cabinet })
    {
        juce::MemoryBlock bytes;
        const auto modified = file.getLastModificationTime();
        expect(file.loadFileAsData(bytes) && bytes.getSize() > 64, "Missing external dependency");
        const auto at = bytes.getSize() - 9;
        bytes[at] ^= 1;
        expect(file.replaceWithData(bytes.getData(), bytes.getSize()) && file.setLastModificationTime(modified)
               && !openProjectMix(song, status) && status.getErrorMessage().contains("stale"),
               "A same-size external asset change did not invalidate the freeze: " + file.getFileName());
        bytes[at] ^= 1;
        expect(file.replaceWithData(bytes.getData(), bytes.getSize()) && openProjectMix(song, status) != nullptr,
               "Restoring external content did not restore the freeze");
    }
    expect(builds == 1, "A frozen source prepared another live processor");
    lane.frozenAudio.clear();
    lane.freezeKey.clear();
    builds = 0;
    ProjectPlayback playback;
    const auto before = Clock::now();
    auto reader = openProjectTracks(song, status);
    expect(reader != nullptr, "Cannot reopen the live source: " + status.getErrorMessage());
    playback.cueTracks(std::move(reader), song.mixSettings(), start + inside, ProjectLoop { start, start + period });
    waitFor([&] { return playback.ready() || playback.failed(); }, "Late loop never primed", 60s);
    const auto primeMs = ms(before);
    expect(playback.start(ProjectPlayback::Mode::audition), "Cannot start late loop");
    juce::AudioBuffer<float> block(2, 511);
    float peakError = 0;
    for (int offset = 0; offset < 2 * period; offset += block.getNumSamples())
    {
        block.clear();
        expect(playback.mix(block, 0, block.getNumSamples(), ProjectPlayback::Mode::audition) == ProjectPlayback::Mix::rendered,
               "Late loop ran out of decoded frames");
        for (int i = 0; i < block.getNumSamples(); ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                const auto error = std::abs(block.getSample(ch, i) - expected.getSample(ch, (offset + inside + i) % period));
                expect(std::isfinite(error), "Invalid model sample");
                peakError = std::max(peakError, error);
            }
    }
    playback.stop();
    std::cout << seconds << " s NAM and IR, freeze " << freezeMs << " ms, frozen seek " << frozenMs
              << " ms, loop prime " << primeMs << " ms, preparations " << builds.load()
              << ", peak error " << peakError << std::endl;
    expect(peakError <= 1e-6f, "Late loop differs from a continuous freeze");
    expect(builds == 1, "Loop wrap rebuilt the rig from the beginning");

    auto interrupted = openProjectTracks(song, status);
    expect(interrupted != nullptr, "Cannot prepare an interrupted seek");
    const std::atomic<bool> decoding { false };
    bindProjectPlayback(*interrupted, { &decoding, {} });
    juce::AudioBuffer<float> discarded(3, 511);
    expect(!interrupted->read(discarded.getArrayOfWritePointers(), 3, start, 511),
           "A canceled seek still decoded the entire performance");
}

/// Feed a recorded DI through the current processor and prepare an aligned alternate with matched loudness.
void liveReampAudition(const juce::File& base)
{
    const auto dry = base.getChildFile("Reamp audition DI.wav");
    const auto wet = base.getChildFile("Reamp audition original.wav");
    fixture(dry, rate, 1, rate / 2);
    fixture(wet, rate, 2, rate / 2);
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    Processor processor;
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    processor.prepareToPlay(rate, 128);
    processor.setMonitorMuted(false);
    auto& preview = *processor.standaloneDIPlayback();
    expect(preview.load(dry).wasOk() && preview.play(), "Could not cue an audition through the Studio input");
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> block(2, 128);
    const auto render = [&]
    {
        juce::FloatVectorOperations::fill(block.getWritePointer(0), -0.4f, block.getNumSamples());
        processor.processBlockBypassed(block, midi);
    };
    for (int i = 0; i < 8; ++i)
        render();
    expect(block.getSample(0, 127) > 0.06f && block.getSample(1, 127) > 0.06f,
           "The live audition did not replace the hardware input ahead of both Studio output channels");
    preview.pause();
    for (int i = 0; i < 8; ++i)
        render();
    expect(std::abs(block.getSample(0, 127) + 0.4f) < 0.00001f, "Stopping the DI did not restore the live input");
    auto rig = processor.snapshotReampRig();
    rig.midiBypass = true;
    juce::MemoryBlock originalDry, originalWet;
    expect(dry.loadFileAsData(originalDry) && wet.loadFileAsData(originalWet), "Cannot snapshot comparison sources");
    const auto matched = makeReampComparison(dry, wet, 400, 680, rate / 4, rig, &rig);
    expect(matched.before.left == matched.after.left && matched.before.right == matched.after.right,
           "The same pinned rig did not null on the same DI");
    RecordingProject song;
    song.folder = base.getChildFile("Comparison");
    song.name = "Comparison";
    ProjectTrack guitar, backing;
    guitar.name = "Guitar";
    backing.name = "Backing";
    guitar.pan = -1.0f;
    backing.pan = 1.0f;
    ProjectClip a, b;
    expect(song.folder.createDirectory().wasOk() && importProjectAudio(song, wet, a).wasOk()
           && importProjectAudio(song, wet, b).wasOk(), "Cannot import audition sources");
    guitar.clips.push_back(a);
    backing.clips.push_back(b);
    song.tracks = { guitar, backing };
    auto inMix = matched;
    auto result = mixProjectComparison(song, a.id, 680, inMix);
    expect(result.wasOk(), result.getErrorMessage());
    auto reference = openProjectMix(song, result);
    juce::AudioBuffer<float> accompaniment(2, rate / 4);
    expect(reference && reference->read(&accompaniment, 0, rate / 4, 680, true, true), "Cannot read backing reference");
    for (int i = 0; i < rate / 4; ++i)
    {
        const auto frame = static_cast<std::size_t>(i);
        expect(inMix.before.left[frame] == matched.before.left[frame] && inMix.after.left[frame] == inMix.before.left[frame]
               && inMix.before.right[frame] == accompaniment.getSample(1, i) && inMix.after.right[frame] == inMix.before.right[frame],
               "In-mix comparison doubled the original guitar or altered the independent backing");
    }
    song.tracks.front().mute = true;
    expect(mixProjectComparison(song, a.id, 680, inMix).failed(), "Muted guitar yielded a false comparison");
    const auto comparison = makeReampComparison(dry, wet, 400, 680, rate / 4, rig);
    juce::MemoryBlock afterDry, afterWet;
    expect(dry.loadFileAsData(afterDry) && wet.loadFileAsData(afterWet) && originalDry == afterDry && originalWet == afterWet,
           "Rig comparison rewrote a source WAV");
    expect(comparison.before.left.size() == rate / 4 && comparison.after.left.size() == comparison.before.left.size()
           && comparison.after.right.size() == comparison.after.left.size()
           && std::abs(comparison.levels.beforeLufs - comparison.levels.afterLufs) < 0.05,
           "The comparison did not preserve stereo phrase length or match the loudness");
    processor.releaseResources();
}

/// Exercise opt-in, ring wrap, project and device revocation, and a chronological mono snapshot.
void lastIdea(const juce::File& base)
{
    Recorder recorder;
    recorder.prepare(rate, 2, 2);
    const auto project = juce::Uuid().toString();
    const auto other = juce::Uuid().toString();
    juce::AudioBuffer<float> input(2, 511);
    input.clear();
    juce::FloatVectorOperations::fill(input.getWritePointer(0), -0.9f, 511);
    recorder.retainIdea(input);
    expect(recorder.ideaInput() < 0 && !recorder.detachIdea(project) && !recorder.enableIdea(project, 2, rate),
           "Idea capture ignored consent or input availability");
    expect(recorder.enableIdea(project, 0, rate), "Cannot opt into idea capture");
    recorder.retainIdea(input);
    recorder.detachIdea();
    expect(!recorder.detachIdea(other) && recorder.enableIdea(other, 1, rate) && !recorder.detachIdea(other),
           "A disabled idea crossed the project boundary");
    expect(recorder.enableIdea(project, 0, rate), "Cannot re-enable idea capture");
    recorder.retainIdea(input);
    expect(!recorder.detachIdea(other), "A different project could request the old ring");
    expect(recorder.enableIdea(project, 0, rate), "Cannot arm for device reset");
    recorder.retainIdea(input);
    recorder.prepare(rate, 2, 2);
    expect(!recorder.detachIdea(project), "A device reset retained audio");
    expect(recorder.enableIdea(project, 1, rate), "Cannot select the second input");
    int frames = 0;
    while (frames < 30 * rate + 1000)
    {
        for (int i = 0; i < 511; ++i)
            input.setSample(1, i, ((frames + i) % 1024) / 1024.0f);
        recorder.retainIdea(input);
        frames += 511;
    }
    auto idea = recorder.detachIdea(project);
    Recorder::Take take;
    expect(idea && idea->frames == 30 * rate && idea->write(base.getChildFile("Ideas"), take).wasOk()
        && !take.hasProcessed && !recorder.detachIdea(project), "Idea snapshot was not a single bounded DI");
    auto reader = AudioFilePlayer::openReader(take.dryFile());
    juce::AudioBuffer<float> output(1, 30 * rate);
    expect(reader && reader->read(&output, 0, 30 * rate, 0, true, false), "Cannot open saved idea");
    for (int i = 0; i < 30 * rate; ++i)
        expect(output.getSample(0, i) == ((frames - 30 * rate + i) % 1024) / 1024.0f, "Idea wrapped out of order or leaked input 1");
}

/// Exercise Recorder MIDI through the standalone callback, including an active overdub and closed workspace.
void recorderMidi(const RecordingProject& project)
{
    using Target = MidiSwitches::Target;
    using Message = juce::MidiMessage;
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    auto processor = std::make_unique<Processor>();
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    processor->prepareToPlay(rate, 128);
    auto& switches = *processor->standaloneMidiSwitches();
    auto& arrangement = *processor->standaloneProjectPlayback();
    auto& recorder = *processor->standaloneRecorder();
    juce::AudioBuffer<float> audio(2, 128);
    const auto render = [&](std::initializer_list<Message> messages)
    {
        juce::MidiBuffer midi;
        int frame = 0;
        for (const auto& message : messages)
            midi.addEvent(message, frame++);
        audio.clear();
        processor->processBlock(audio, midi);
        switches.takeToggles();
    };
    const auto cc = [](int control, int value = 127) { return Message::controllerEvent(4, control, value); };
    const auto note = Message::noteOn(2, 42, static_cast<juce::uint8>(100));
    switches.learn(Target::recorderRecord);
    expect(switches.learning() == Target::none, "Recorder Learn armed outside its workspace");
    switches.setRecorderEnabled(true);
    switches.learn(Target::recorderRecord);
    render({ Message::noteOff(2, 42), cc(44, 0) });
    expect(switches.learning() == Target::recorderRecord, "A release trained the Recorder binding");
    render({ note });
    expect(switches.binding(Target::recorderRecord).number == 42 && !switches.takeRecorderAction(),
           "Note Learn missed the press or also queued Record");

    constexpr std::array targets { Target::recorderPlay, Target::recorderPause, Target::recorderStop,
        Target::recorderLoop, Target::recorderArm, Target::recorderPreviousTake, Target::recorderNextTake,
        Target::recorderMetronome, Target::recorderTapTempo, Target::recorderKeep, Target::recorderFavorite,
        Target::recorderRetry, Target::recorderMarker };
    for (std::size_t i = 0; i < targets.size(); ++i)
    {
        switches.learn(targets[i]);
        render({ cc(45 + static_cast<int>(i)) });
        expect(switches.binding(targets[i]).channel == 4 && !switches.takeRecorderAction(),
               "A learned Recorder CC failed to bind or also triggered its action");
    }
    const auto saved = switches.saveAssignments();
    MidiSwitches restored;
    expect(restored.restoreAssignments(*saved) && restored.saveAssignments()->isEquivalentTo(saved.get(), true)
           && !MidiSwitches::liveSceneIndex(Target::recorderRecord), "Recorder settings or Live target boundaries changed");
    render({ note, Message::controllerEvent(3, 45, 127), cc(45, 0), cc(45) });
    const auto record = switches.takeRecorderAction();
    const auto play = switches.takeRecorderAction();
    expect(record && record->target == Target::recorderRecord && play && play->target == Target::recorderPlay
           && !switches.takeRecorderAction(), "Recorder matching ignored the MIDI channel or arrival order");

    cueTracks(arrangement, project, 256);
    expect(arrangement.start(ProjectPlayback::Mode::overdub), "Could not start the MIDI overdub");
    const auto root = project.folder.getChildFile("MIDI captures");
    expect(root.createDirectory().wasOk(), "Could not create MIDI recording fixture");
    Recorder::StartOptions options;
    options.projectOverdub = true;
    expect(recorder.start(root, options), "Could not start the MIDI recording writer");
    waitFor([&] { return recorder.state() == Recorder::State::recording; }, "MIDI overdub did not start");
    switches.setLooperEnabled(true);
    render({ Message::controllerEvent(1, 80, 127), cc(46), cc(47) });
    const auto pause = switches.takeRecorderAction();
    const auto stop = switches.takeRecorderAction();
    expect(pause && pause->target == Target::recorderPause && stop && stop->target == Target::recorderStop
           && processor->standaloneLooper()->status().state == PerformanceLooper::State::empty,
           "Recorder transport MIDI was lost or activated the Looper during an overdub");
    recorder.stop();
    waitFor([&] { return !Recorder::busy(recorder.state()); }, "MIDI recording writer did not finish");
    arrangement.stop();

    render({ cc(54), cc(54), cc(55), cc(56), cc(56), cc(57) });
    for (const auto target : { Target::recorderKeep, Target::recorderFavorite, Target::recorderRetry, Target::recorderMarker })
    {
        const auto press = switches.takeRecorderAction();
        expect(press && press->target == target, "Review switch repeated or reordered a command");
    }
    expect(!switches.takeRecorderAction(), "Duplicate retry was not debounced");
    render({ cc(53) });
    const auto tap = switches.takeRecorderAction();
    expect(tap && tap->target == Target::recorderTapTempo && tap->tapTimeMs > 0.0,
           "The deferred tap did not retain its callback timestamp");
    std::optional<double> previous;
    expect(!tempoFromTap(tap->tapTimeMs, previous) && tempoFromTap(tap->tapTimeMs + 500.0, previous) == 120.0,
           "Tap timing was not calculated from the MIDI timestamp");

    render({ cc(47) });
    switches.setRecorderEnabled(false);
    render({ note });
    switches.setRecorderEnabled(true);
    expect(!switches.takeRecorderAction(), "An obsolete Recorder command crossed workspace visits");
    render({ cc(47) });
    switches.clear(Target::recorderStop);
    expect(!switches.takeRecorderAction(), "Clearing the Stop binding left a stale queued stop");
    processor->releaseResources();
}

/// Verify the monitor click resumes at the arrangement beat phase when a block wraps the project loop.
void projectMetronome(RecordingProject project)
{
    project.masterMute = true;
    project.tempo = 120.0;
    const ProjectLoop region { 0, rate };
    ProjectPlayback playback;
    cueTracks(playback, project, region.end - 16, region);
    expect(playback.start(ProjectPlayback::Mode::audition), "Could not start the project click fixture");
    Metronome metronome;
    metronome.prepare(rate);
    metronome.setEnabled(true);
    juce::AudioBuffer<float> output(2, 256);
    output.clear();
    expect(playback.mix(output, 0, 256, ProjectPlayback::Mode::audition, &metronome) == ProjectPlayback::Mix::rendered
           && output.getMagnitude(0, 0, 16) == 0.0f && output.getMagnitude(0, 16, 240) > 0.01f
           && playback.position() == 240, "The project click did not follow the exact loop boundary");
    metronome.setEnabled(false);
    output.clear();
    playback.mix(output, 0, 256, ProjectPlayback::Mode::audition, &metronome);
    expect(output.getMagnitude(0, 256) == 0.0f, "The disabled project metronome emitted audio");
    metronome.setEnabled(true);
    juce::AudioBuffer<float> clicks(2, 72000 + 128);
    clicks.clear();
    metronome.mixTimeline(clicks, 0, clicks.getNumSamples(), 0, 120.0, { 6, 8, 2 });
    expect(clicks.getMagnitude(0, 5000, 500) == 0.0f && clicks.getMagnitude(0, 6000, 128) > 0.001f
           && clicks.getMagnitude(0, 12000, 128) > clicks.getMagnitude(0, 6000, 128)
           && clicks.getMagnitude(0, 72000, 128) == clicks.getMagnitude(0, 0, 128),
           "Six-eight metronome placed a subdivision, beat or bar accent at the wrong sample");
}

/// Stream a loop through variable callback sizes, then audition source windows from independent inputs.
void repeatedOverdub(const juce::File& root)
{
    RecordingProject project;
    project.folder = root.getChildFile("Loop Session");
    project.name = "Loop Session";
    ProjectTrack guitar, mic;
    guitar.name = "Guitar";
    guitar.role = ProjectTrackRole::guitar;
    mic.name = "Mic";
    mic.role = ProjectTrackRole::inputTwo;
    mic.pan = 1.0f;
    project.tracks = { guitar, mic };
    const auto path = project.folder.getChildFile("takes");
    expect(path.createDirectory().wasOk() && project.save().wasOk(), "Could not create a loop project");

    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    Processor processor;
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    auto layout = processor.getBusesLayout();
    layout.inputBuses.set(0, juce::AudioChannelSet::stereo());
    expect(processor.setBusesLayout(layout), "Could not enable stereo for the loop take");
    processor.setMonitorMuted(true);
    processor.prepareToPlay(rate, 512);

    constexpr int first = 531, period = 2401, total = 2 * period + 121;
    auto& playback = *processor.standaloneProjectPlayback();
    auto& recorder = *processor.standaloneRecorder();
    cueTracks(playback, project, first, ProjectLoop { first, first + period }, first + period);
    expect(playback.start(ProjectPlayback::Mode::overdub), "Could not start repeated playback");

    const auto latency = processor.getLatencySamples();
    ProjectRecording placement;
    placement.projectId = project.id;
    placement.primaryTrack = guitar.id;
    placement.secondaryTrack = mic.id;
    placement.start = first;
    placement.loopFrames = period;
    placement.sampleRate = rate;
    placement.offset = -23;
    placement.dual = true;
    Recorder::StartOptions options;
    options.alignProcessed = true;
    options.saveMicrophone = true;
    options.monoDryInput = 0;
    options.projectOverdub = true;
    options.projectJournal = placement.serialize();
    expect(recorder.start(path, options), "Could not start recording loop passes");
    waitFor([&] { return recorder.state() == Recorder::State::recording; }, "Loop take did not start");
    juce::MidiBuffer midi;
    for (int done = 0; done < total;)
    {
        const auto frames = std::min(done % 2 == 0 ? 197 : 431, total - done);
        juce::AudioBuffer<float> samples(2, frames);
        for (int i = 0; i < frames; ++i)
        {
            const auto amplitude = static_cast<float>(1 + (done + i) / period) * 0.15f;
            samples.setSample(0, i, amplitude);
            samples.setSample(1, i, -amplitude);
        }
        checkedBlock(processor, samples, midi);
        expect(samples.getMagnitude(0, frames) == 0.0f, "Padded loop playback was not silent");
        done += frames;
        expect(playback.position() == first + done % period, "An overdub loop skipped or repeated a transport frame");
    }
    recorder.stop();
    juce::AudioBuffer<float> drain(2, latency);
    drain.clear();
    checkedBlock(processor, drain, midi);
    waitFor([&] { return recorder.state() == Recorder::State::saved; }, "Repeated take was not finalized");
    const auto take = recorder.latestTake().value();
    expect(take.frames == total && take.projectJournalFile().existsAsFile(), "Repeated take or its journal was lost");
    expect(placeProjectRecording(project, placement, take).wasOk(), "Could not place the repeated take");
    expect(project.tracks.size() == 3 && project.passesFor(placement.id) == std::vector<int>({ 1, 2, 3 }),
           "Loop pass count or linked track was wrong");
    expect(project.activePasses.at(placement.id) == 2, "The partial final pass replaced the newest complete pass");
    const auto& wet = project.tracks[0].clips[1];
    const auto& secondary = project.tracks[1].clips[1];
    const auto& dry = project.tracks[2].clips[1];
    expect(wet.start == first - 23 && dry.start == wet.start && secondary.start == wet.start
           && wet.offset == period && wet.length == period
           && project.tracks[0].clips.back().length == 121 && dry.offset == period && secondary.offset == period && dry.length == period,
           "Loop stems did not retain shared placement or source offsets");

    project.tracks[0].mute = true;
    const auto audition = [&](int pass, float expected)
    {
        expect(project.selectPass(placement.id, pass), "Could not select the captured pass");
        auto reader = mix(project);
        juce::AudioBuffer<float> result(2, 32);
        expect(reader->read(&result, 0, 32, first - 23, true, true)
               && std::abs(result.getSample(1, 0) - expected) < 0.00001f,
               "Playback used a different pass or summed multiple alternates");
    };
    audition(1, -0.15f);
    audition(2, -0.30f);
    audition(3, -0.45f);
    expect(project.save().wasOk(), "Could not save the loop take selection");
    expect(int(juce::JSON::parse(project.folder.getChildFile("project.json").loadFileAsString())["schema"]) == 2,
           "A playlist project could be opened as overlapping clips by a version 1 reader");
    RecordingProject loaded;
    expect(RecordingProject::load(project.folder.getChildFile("project.json"), loaded).wasOk()
           && loaded.activePasses == project.activePasses && findProjectRecoveries(loaded).empty(),
           "The manifest lost the selection or rediscovered an already placed recording");
    processor.releaseResources();
}

/// Exercise the standalone processor with its editor closed, then deliver the reopened song from one session.
void performanceSession(const juce::File& root)
{
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    Processor processor;
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    processor.prepareToPlay(rate, 511);
    RecordingProject song;
    song.name = "Studio session";
    song.folder = root.getChildFile(song.name);
    song.tempo = 240;
    song.meter = { 2, 4, 1 };
    song.punchPreRoll = { 2 };
    song.punchPostRoll = { 1 };
    const auto takes = song.folder.getChildFile("takes");
    expect(takes.createDirectory().wasOk(), "Cannot create studio session");
    const auto backing = root.getChildFile("Studio backing.wav");
    constexpr int duration = 96000, first = 48000, period = 24000;
    fixture(backing, rate, 2, duration);
    ProjectTrack accompaniment;
    accompaniment.name = "Accompaniment";
    accompaniment.role = ProjectTrackRole::backing;
    accompaniment.gainDb = -9;
    ProjectClip bed;
    expect(importProjectAudio(song, backing, bed).wasOk(), "Cannot import stereo accompaniment");
    accompaniment.clips.push_back(bed);
    song.tracks.push_back(accompaniment);
    for (const auto* name : { "Rhythm L", "Rhythm R", "Solo" })
    {
        ProjectTrack part;
        part.name = name;
        part.role = ProjectTrackRole::guitar;
        part.gainDb = -9;
        song.tracks.push_back(part);
    }
    song.tracks[1].pan = -1;
    song.tracks[2].pan = 1;
    song.tracks[1].outputGroup = song.tracks[2].outputGroup = 1;
    auto& recorder = *processor.standaloneRecorder();
    auto& playback = *processor.standaloneProjectPlayback();
    juce::MidiBuffer midi;
    const auto capture = [&](int lane, int frames, int seed, bool looping, bool punch)
    {
        ProjectRecording recording;
        recording.projectId = song.id;
        recording.primaryTrack = song.tracks[static_cast<std::size_t>(lane)].id;
        recording.sampleRate = rate;
        recording.start = punch ? song.punchPreRollStart() : looping ? first : 0;
        recording.dual = true;
        auto cue = song;
        if (punch)
        {
            recording.punch = song.loop;
            expect(cue.maskRange(lane, song.loop).wasOk(), "Cannot mask punched phrase");
        }
        if (looping)
            recording.loopFrames = period;
        auto route = song.inputMonitorMix(std::array { lane });
        route.punch = recording.punch;
        playback.setInputMonitor(route);
        cueTracks(playback, cue, recording.start, looping ? std::optional { ProjectLoop { first, first + period } } : std::nullopt);
        expect(playback.start(ProjectPlayback::Mode::overdub), "Cannot cue studio overdub");
        Recorder::StartOptions options;
        options.monoDryInput = 0;
        options.alignProcessed = options.projectOverdub = true;
        options.projectJournal = recording.serialize();
        processor.getStateInformation(options.rigState);
        expect(recorder.start(takes, options), "Cannot start studio capture");
        waitFor([&] { return recorder.state() == Recorder::State::recording; }, "Studio capture did not start");
        for (int start = 0; start < frames; start += 511)
        {
            const auto count = std::min(511, frames - start);
            juce::AudioBuffer<float> block(2, count);
            block.clear();
            for (int i = 0; i < count; ++i)
            {
                const auto t = double(start + i) / rate;
                const auto pitch = 99.0 + seed * 11.0 + (looping ? ((start + i) / period) * 33.0 : 0.0);
                block.setSample(0, i, static_cast<float>(0.08 * std::sin(juce::MathConstants<double>::twoPi * pitch * t)));
            }
            checkedBlock(processor, block, midi);
        }
        recorder.stop();
        juce::AudioBuffer<float> drain(2, 511);
        drain.clear();
        checkedBlock(processor, drain, midi);
        waitFor([&] { return !Recorder::busy(recorder.state()); }, "Studio capture failed to drain");
        playback.stop();
        expect(recorder.state() == Recorder::State::saved, recorder.notice());
        const auto take = recorder.latestTake().value();
        expect(take.frames == frames && take.rigFile().existsAsFile(), "Studio overdub lost audio or rig");
        const auto placed = placeProjectRecording(song, recording, take);
        expect(placed.wasOk() && song.save().wasOk(), placed.getErrorMessage());
        // Match the editor's journal retirement so undo cannot advertise a completed take as interrupted.
        expect(take.projectJournalFile().deleteFile(), "Cannot retire studio capture journal");
        return std::pair { recording, take };
    };
    const auto left = capture(1, duration, 1, false, false);
    const auto right = capture(2, duration, 2, false, false);
    expect(!left.second.dryFile().hasIdenticalContentTo(right.second.dryFile()), "Rhythm performances were duplicated");
    const auto [lead, source] = capture(3, period * 4, 3, true, false);
    juce::MemoryBlock dry, wet;
    expect(source.dryFile().loadFileAsData(dry) && source.wetFile().loadFileAsData(wet), "Cannot read lead sources");
    for (int i = 0; i < 3; ++i)
        expect(song.promotePhrase(lead.id, std::array { 2, 4, 1 }[i], { first + i * 8000, first + (i + 1) * 8000 }).wasOk(),
               "Cannot comp studio performance");
    song.loop = { first + 8000, first + 16000 };
    const auto beforePunch = song;
    const auto punched = capture(3, static_cast<int>(song.punchPostRollEnd() - song.punchPreRollStart()), 4, false, true);
    expect(punched.second.frames == 80000 && song.tracks[3].clips.back().length == 8000, "Punch lost rolls or changed phrase length");
    std::vector<RecordingProject> undo { beforePunch }, redo;
    expect(song.restoreEdit(undo, redo).wasOk() && song.tracks[3].clips == beforePunch.tracks[3].clips
        && song.tracks[6].clips == beforePunch.tracks[6].clips && punched.second.wetFile().existsAsFile(),
        "Undo did not restore the processed and DI composites");
    ProjectClip composite;
    const auto input = song.folder.getChildFile("Solo DI.wav");
    expect(writeCompositeDI(song, 6, input, composite).wasOk() && composite.length == period, "Studio DI length changed");
    auto* gain = processor.automation().getParameter(parameters[index(Param::input)].id);
    expect(gain != nullptr, "Missing Studio input gain");
    gain->setValueNotifyingHost(gain->convertTo0to1(-4.5f));
    juce::MemoryBlock alternate;
    processor.getStateInformation(alternate);
    const auto rig = processor.decodeReampRig(alternate);
    expect(rig.has_value(), "Cannot prepare alternate Studio rig");
    const auto output = reampProjectInput({ song.folder, period, rate }, input, takes, *rig, false);
    expect(output.status.wasOk(), output.status.getErrorMessage());
    ProjectTrack version;
    version.name = "Alternate lead";
    version.role = ProjectTrackRole::reamped;
    version.mute = true;
    composite.asset = "takes/" + output.folder.getFileName() + "/Reamped.wav";
    version.clips.push_back(composite);
    song.tracks.push_back(version);
    song.tracks[1].automation.send = 0.2f;
    song.tracks[3].automation.points = { { first, 0, 0, 0.25f }, { first + 8000, 3, 0, 0.4f }, { first + period, 0, 0, 0.25f } };
    expect(song.save().wasOk(), "Cannot save finished studio project");
    RecordingProject reopened;
    expect(RecordingProject::load(song.folder.getChildFile("project.json"), reopened).wasOk()
        && findProjectRecoveries(reopened).empty() && reopened.tracks[3].clips == beforePunch.tracks[3].clips && reopened.tracks[6].mute
        && reopened.tracks[6].clips == beforePunch.tracks[6].clips, "Studio session failed to reopen");
    using Source = ProjectDelivery::Source;
    const ProjectLoop all { 0, duration };
    const auto folder = song.folder;
    const std::array deliveries { ProjectDelivery { Source::master, folder.getChildFile("Performance.wav"), all, 32 },
                                  ProjectDelivery { Source::backing, folder.getChildFile("Practice.wav"), all },
                                  ProjectDelivery { Source::dry, folder.getChildFile("Dry"), all, 32 },
                                  ProjectDelivery { Source::groups, folder.getChildFile("Grouped"), all } };
    const auto result = exportProjectBatch(reopened, deliveries);
    expect(result.wasOk(), result.getErrorMessage());
    juce::MemoryBlock dryAfter, wetAfter;
    expect(source.dryFile().loadFileAsData(dryAfter) && dryAfter == dry && source.wetFile().loadFileAsData(wetAfter)
        && wetAfter == wet && folder.getChildFile("Dry").getNumberOfChildFiles(juce::File::findFiles, "*.wav") == 3
        && folder.getChildFile("Grouped/Hall Return.wav").existsAsFile(), "Delivery changed source audio or lost stems");
    processor.releaseResources();
}

/// Compare the callback, cropped float mix and sum of aligned 24-bit stems on the same automation clock.
void automatedMix(const RecordingProject& fixture)
{
    auto song = fixture;
    song.folder = fixture.folder.getSiblingFile("Automation");
    song.id = juce::Uuid().toString();
    song.name = "Automation";
    song.tempoChanges = { { 10003, 150, { 4, 4, 1 } }, { 17517, 150, { 3, 8, 1 } } };
    expect(fixture.folder.copyDirectoryTo(song.folder), "Cannot copy automated project");
    auto rhythm = song.tracks.front();
    rhythm.id = juce::Uuid().toString();
    rhythm.name = "Rhythm R";
    rhythm.clips.front().id = juce::Uuid().toString();
    rhythm.clips.front().offset -= 5;
    rhythm.pan = 1.0f;
    rhythm.outputGroup = song.tracks.front().outputGroup = 1;
    rhythm.automation.send = 0.3f;
    song.tracks.push_back(rhythm);
    song.groups.front().gainDb = -6.0f;
    auto& lead = song.tracks[1];
    lead.name = "Lead";
    lead.role = ProjectTrackRole::audio;
    lead.pan = 0.0f;
    lead.automation.points = { { 0, -6, 0, 0 }, { 8000, 3, -0.5f, 0.4f }, { 16000, 0, 0, 0.1f } };
    lead.automation.invert = true;
    const ProjectLoop range { 7000, 22000 };
    song.markers.push_back({ juce::Uuid().toString(), "Solo", range.start, range.end, 2 });
    // Give the transfer a positive first transient and a negative last transient on the left bus.
    juce::AudioBuffer<float> edges(1, 15000);
    edges.clear();
    edges.setSample(0, 0, 0.5f);
    edges.setSample(0, 14999, -0.5f);
    ProjectClip sync;
    sync.start = range.start;
    sync.length = 15000;
    sync.asset = "audio/Transfer edges.wav";
    juce::WavAudioFormat wav;
    const auto edgeFormat = juce::AudioFormatWriterOptions{}.withSampleRate(rate).withNumChannels(1).withBitsPerSample(24);
    expect(writeAudioFile(song.folder.getChildFile(sync.asset), wav, edgeFormat, [&](auto& writer)
    {
        return writer.writeFromAudioSampleBuffer(edges, 0, 15000) ? juce::Result::ok() : juce::Result::fail("Sync fixture failed");
    }).wasOk(), "Cannot write edge transients");
    song.tracks.front().clips.push_back(sync);
    expect(song.save().wasOk() && RecordingProject::load(song.folder.getChildFile("project.json"), song).wasOk()
        && song.markers.back().end == range.end && song.tracks[1].automation.at(4000).gainDb == -1.5f, "Invalid mix recall");
    expect(song.tempoChanges.size() == 2 && song.barsBefore(17517) == 2 && song.tracks[0].clips[0].start == 6,
           "Tempo map recall moved recorded audio");
    auto copy = song;
    const std::array selected { 0, 1 };
    const auto before = copy.tracks[1].automation;
    expect(copy.copyRange(selected, range, 50000, true).wasOk() && copy.tracks.back().clips == song.tracks.back().clips
        && copy.markers.front().position == song.markers.front().position, "Range copy moved an unrelated lane or marker");
    for (int i = 0; i < 15000; ++i)
    {
        auto expected = before.at(range.start + i);
        expected.frame = 50000 + i;
        const auto point = copy.tracks[1].automation.at(expected.frame);
        expect(std::abs(point.gainDb - expected.gainDb) < 1e-5f && std::abs(point.balance - expected.balance) < 1e-5f
            && std::abs(point.send - expected.send) < 1e-5f, "Range copy changed interpolated automation");
    }
    expect(copy.tracks[1].automation.at(49999).gainDb == before.at(49999).gainDb
        && copy.tracks[1].automation.at(65000).gainDb == before.at(65000).gainDb, "Copy changed surrounding automation");
    copy.tracks[1].clips.back().locked = true;
    const auto clips = copy.tracks[0].clips;
    expect(copy.copyRange(selected, range, 50000, false).failed() && copy.tracks[0].clips == clips,
           "A range collision left a partial edit");
    expect(copy.copyRange(selected, range, 65000, false).wasOk() && copy.tracks[1].automation.at(66000).gainDb == before.at(66000).gainDb,
           "Audio-only duplicate changed automation");
    auto mapped = song;
    mapped.timeline.grid = ProjectTimelineSettings::Grid::bar;
    mapped.timeline.snapGrid = true;
    expect(mapped.snapFrame(17400, 0) == 17517, "Snap ignored a nearby meter change");
    expect(std::abs(mapped.gridStepFrames(17517) - 28800) < 1e-9, "3/8 bar length drifted at 150 BPM");
    expect(mapped.rollBoundary(27117, { 0, 2, 0 }, -1) == 0, "Roll crossed project zero");
    // 1.5 eighths, then 7514 frames at 150 BPM, then 3129 frames at the initial 100 BPM.
    expect(mapped.rollBoundary(31917, { 0, 2, 0 }, -1) == 6874, "Mapped roll drifted across two changes");
    mapped.masterMute = true;
    ProjectPlayback clickTransport;
    cueTracks(clickTransport, mapped, 0);
    expect(clickTransport.start(ProjectPlayback::Mode::audition), "Cannot cue tempo map");
    Metronome click;
    click.prepare(rate);
    click.setEnabled(true);
    juce::AudioBuffer<float> ticks(2, 30000), expectedTicks(2, 30000);
    ticks.clear();
    expectedTicks.clear();
    for (int i = 0; i < 30000; i += 511)
        expect(clickTransport.mix(ticks, i, std::min(511, 30000 - i), ProjectPlayback::Mode::audition, &click)
            == ProjectPlayback::Mix::rendered, "Tempo change interrupted transport");
    click.mixTimeline(expectedTicks, 0, 10003, 0, 100, {});
    click.mixTimeline(expectedTicks, 10003, 7514, 0, 150, {});
    click.mixTimeline(expectedTicks, 17517, 12483, 0, 150, { 3, 8, 1 });
    for (int i = 0; i < 30000; ++i)
        expect(ticks.getSample(0, i) == expectedTicks.getSample(0, i), "Click missed the mapped downbeat");
    const auto file = song.folder.getChildFile("Full.wav");
    expect(exportProjectMix(song, file, 32).wasOk(), "Could not render automated mix");
    auto reader = AudioFilePlayer::openReader(file);
    juce::AudioBuffer<float> full(2, 24000);
    expect(reader && reader->read(&full, 0, 24000, 0, true, true), "Could not read automated mix");
    auto envelope = song.tracks[1].automation;
    const auto prior = envelope;
    const ProjectTouch touch { 1, ProjectTouch::Control::level };
    const std::array<std::pair<std::int64_t, float>, 2> gesture { { { 6000, 0.5f }, { 9000, 1.0f } } };
    expect(envelope.writeGesture(touch, gesture, rate).wasOk() && envelope.at(6000).gainDb == -24.0f
        && envelope.at(9000).gainDb == 12.0f && envelope.at(9480).gainDb == prior.at(9480).gainDb
        && envelope.at(8000).balance == prior.at(8000).balance && envelope.at(8000).send == prior.at(8000).send,
           "Touch lost its return ramp or changed another control");
    auto settings = song.mixSettings();
    settings.touch = touch;
    ProjectRouting touched, baseline;
    touched.prepare(rate, settings);
    baseline.prepare(rate, song.mixSettings());
    touched.begin(1024);
    baseline.begin(1024);
    touched.setTouch(0.5f);
    for (int i = 0; i < 1024; ++i)
    {
        if (i == 512)
            touched.setTouch(-1);
        const auto live = touched.route(1, 6000 + i, i, { 1, 1 });
        const auto expected = baseline.route(1, 6000 + i, i, { 1, 1 });
        if (i == 511)
            expect(std::abs(live[0] + juce::Decibels::decibelsToGain(-24.0f)) < 1e-6f, "Touch did not reach its gain");
        if (i == 1023)
            expect(live == expected, "Touch did not return to Read");
    }
    ProjectPlayback transport;
    cueTracks(transport, song, 0);
    expect(transport.start(ProjectPlayback::Mode::audition), "Cannot start automated mix");
    juce::AudioBuffer<float> live(2, 24000);
    live.clear();
    for (int i = 0; i < 24000; i += 511)
        expect(transport.mix(live, i, std::min(511, 24000 - i), ProjectPlayback::Mode::audition) == ProjectPlayback::Mix::rendered,
               "Automation interrupted playback");
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < 24000; ++i)
            expect(std::abs(full.getSample(ch, i) - live.getSample(ch, i)) < 1e-6f, "Automation playback and export diverged");
    const auto meters = transport.readMeters();
    expect(meters.tracks[0].hallPeak == 0.0f && meters.tracks[1].hallPeak > 0.0f
        && meters.tracks[2].hallPeak > 0.0f
        && std::abs(meters.tracks[2].hallPeak - 0.3f * meters.tracks[2].peak[1]) < 1e-6f,
           "Hall meters lost send gain or included another track");
    cueTracks(transport, song, range.start);
    expect(transport.start(ProjectPlayback::Mode::audition), "Seek into boost failed");
    live.clear();
    expect(transport.mix(live, 0, 4096, ProjectPlayback::Mode::audition) == ProjectPlayback::Mix::rendered,
           "Seek into boost interrupted");
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < 4096; ++i)
            expect(std::abs(full.getSample(ch, i + 7000) - live.getSample(ch, i)) < 1e-6f, "Seek lost Hall or automation history");
    transport.prepareInputMonitor(rate, 512);
    ProjectInputMonitorMix mono;
    mono.mono = true;
    transport.setInputMonitor(mono);
    transport.stageInputMonitor(live, 2, false);
    transport.applyMonitorWidth(live);
    for (int i = 480; i < 4096; ++i)
        expect(live.getSample(0, i) == live.getSample(1, i)
            && std::abs(live.getSample(0, i) - 0.5f * (full.getSample(0, 7000 + i) + full.getSample(1, 7000 + i))) < 1e-6f,
            "Monitor-only fold-down changed the mid signal");
    const auto solo = song.folder.getChildFile("Solo.wav");
    expect(exportProjectMix(song, solo, 32, {}, range).wasOk()
        && exportProjectStems(song, song.folder, {}, range, { true, {}, true }).wasOk(), "Automated stem export failed");
    const auto stems = song.folder.getChildFile("Automation Stems");
    constexpr int frames = 15000;
    juce::AudioBuffer<float> buffer(2, frames), sum(2, frames);
    sum.clear();
    for (const auto* name : { "Group 1.wav", "02 Lead.wav", "Hall Return.wav" })
    {
        auto stem = AudioFilePlayer::openReader(stems.getChildFile(name));
        expect(stem && stem->lengthInSamples == frames && stem->read(&buffer, 0, frames, 0, true, true)
            && buffer.getMagnitude(0, frames) > 0.0001f, "Missing or silent stem");
        for (int ch = 0; ch < 2; ++ch)
            sum.addFrom(ch, 0, buffer, ch, 0, frames);
    }
    const auto manifest = juce::JSON::parse(stems.getChildFile("manifest.json"));
    auto cropped = AudioFilePlayer::openReader(solo);
    expect(manifest["tempoChanges"].size() == 2 && int(manifest["origin"]) == range.start && cropped && cropped->read(&buffer, 0, frames, 0, true, true),
           "Missing stem origin or region");
    expect(sum.getSample(0, 0) - sum.getSample(0, 1) > 0.2f
        && sum.getSample(0, frames - 1) - sum.getSample(0, frames - 2) < -0.2f, "Transfer shifted the edge transients");
    float residual = 0;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < frames; ++i)
        {
            expect(buffer.getSample(ch, i) == full.getSample(ch, i + 7000), "Region lost Hall history");
            residual = std::max(residual, std::abs(buffer.getSample(ch, i) - sum.getSample(ch, i)));
        }
    std::cout << "Stem peak residual: " << residual << " (limit 1e-6)\n";
    expect(residual < 1e-6f, "Stem sum differs from the linear pre-master mix");

    using Source = ProjectDelivery::Source;
    const auto master = song.folder.getChildFile("Batch Master.flac");
    const auto wet = song.folder.getChildFile("Batch Hall.wav");
    const auto group = song.folder.getChildFile("Batch Groups");
    std::array rows { ProjectDelivery { Source::master, master, range, 24, 100 },
                      ProjectDelivery { Source::hall, wet, range, 32, 100 },
                      ProjectDelivery { Source::groups, group, range, 24, 100 } };
    const auto batch = exportProjectBatch(song, rows);
    expect(batch.wasOk(), batch.getErrorMessage());
    for (const auto& file : { master, wet, group.getChildFile("Hall Return.wav"), group.getChildFile("Group 1.wav") })
    {
        auto check = AudioFilePlayer::openReader(file);
        expect(check && check->lengthInSamples == frames + 4800, "Wrong aligned batch length");
    }
    ProjectMixExportOptions withTail;
    withTail.tailMilliseconds = 1800;
    const auto decayFile = song.folder.getChildFile("With decay.wav");
    expect(exportProjectMix(song, decayFile, 32, {}, {}, withTail).wasOk(), "Cannot render reference decay");
    auto decayReader = AudioFilePlayer::openReader(decayFile);
    const auto first = song.end() - 139;
    const int count = 139 + 86400;
    juce::AudioBuffer<float> expectedDecay(2, count), actualDecay(2, count);
    expect(decayReader && decayReader->read(&expectedDecay, 0, count, first, true, true)
        && expectedDecay.getMagnitude(139, 4800) > 1e-5f, "Reference Hall tail is missing");
    cueTracks(transport, song, first);
    expect(transport.start(ProjectPlayback::Mode::audition), "Cannot audition decay");
    actualDecay.clear();
    for (int i = 0; i < count; i += 511)
    {
        const auto state = transport.mix(actualDecay, i, std::min(511, count - i), ProjectPlayback::Mode::audition);
        expect(state == (i + 511 >= count ? ProjectPlayback::Mix::exhausted : ProjectPlayback::Mix::rendered)
            && transport.position() == song.end(), "Tail changed transport timing");
    }
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < count; ++i)
            expect(std::abs(actualDecay.getSample(ch, i) - expectedDecay.getSample(ch, i)) < 1e-6f,
                   "The live return tail differed from export");
    rows[0].output = song.folder.getChildFile("Unpublished.flac");
    expect(exportProjectBatch(song, rows).failed() && !rows[0].output.exists(), "Late collision partially published a batch");
}

/// Promote three phrases from four passes and verify source offsets against a single continuous mono render.
void phraseAssembly(const juce::File& root)
{
    RecordingProject song;
    song.folder = root.getChildFile("Composite");
    song.name = "Composite";
    ProjectTrack guitar;
    guitar.name = "Lead";
    guitar.role = ProjectTrackRole::guitar;
    song.tracks.push_back(guitar);
    // Avoid an integer number of fixture cycles so the four performances have distinct samples.
    constexpr int period = 12003;
    Recorder::Take take { song.folder.getChildFile("takes/Lead"), 4 * period, rate };
    expect(take.folder.createDirectory().wasOk(), "Could not create phrase folder");
    fixture(take.dryFile(), rate, 1, 4 * period);
    fixture(take.wetFile(), rate, 2, 4 * period);
    ProjectRecording session;
    session.projectId = song.id;
    session.sampleRate = rate;
    session.primaryTrack = guitar.id;
    session.dual = true;
    session.loopFrames = period;
    session.start = 500;
    expect(placeProjectRecording(song, session, take).wasOk(), "Could not place four passes");
    const auto original = song;
    constexpr int phrase = period / 3;
    const auto partners = song.editGroup({ { 0, 3 } });
    expect(partners.size() == 2 && partners[1].first == 1, "Linked group did not find the active DI partner");
    std::vector<RecordingProject> undo, redo;
    for (int i = 0; i < 3; ++i)
    {
        undo.push_back(song);
        expect(song.promotePhrase(session.id, std::array { 2, 4, 1 }[i], { 500 + i * phrase, 500 + (i + 1) * phrase }).wasOk(),
               "Could not promote linked phrase");
    }
    const auto complete = song;
    const auto previous = undo.back();
    expect(song.restoreEdit(undo, redo).wasOk() && song.tracks[0].clips == previous.tracks[0].clips
        && song.tracks[1].clips == previous.tracks[1].clips, "Comp undo left inconsistent edits");
    expect(song.restoreEdit(redo, undo).wasOk() && song.tracks[0].clips == complete.tracks[0].clips
        && song.tracks[1].clips == complete.tracks[1].clips, "Comp redo lost a linked edit");
    expect(song.save().wasOk() && RecordingProject::load(song.folder.getChildFile("project.json"), song).wasOk()
        && song.tracks[1].mute, "Could not reopen composite");
    for (const auto& track : song.tracks)
    {
        int length = 0;
        for (const auto& clip : track.clips)
            if (song.isActive(clip))
            {
                const auto relative = clip.start - 500;
                expect(clip.length == phrase && clip.pass == std::array { 2, 4, 1 }[relative / phrase]
                    && clip.offset == (clip.pass - 1) * period + relative, "Composite choice or offset changed");
                length += static_cast<int>(clip.length);
            }
        expect(length == period, "Composite has gaps or doubled sources");
    }
    ProjectClip rendered;
    const auto file = song.folder.getChildFile("Composite DI.wav");
    auto status = writeCompositeDI(song, 1, file, rendered);
    expect(status.wasOk() && rendered.start == 500 && rendered.length == period, status.getErrorMessage());
    juce::AudioBuffer<float> raw(1, 4 * period), assembled(1, period);
    auto dry = AudioFilePlayer::openReader(take.dryFile());
    auto result = AudioFilePlayer::openReader(file);
    expect(dry && result && dry->read(&raw, 0, 4 * period, 0, true, false)
        && result->read(&assembled, 0, period, 0, true, false), "Unreadable composite");
    for (int i = 0; i < period; ++i)
        expect(assembled.getSample(0, i) == raw.getSample(0, i + std::array { 1, 3, 0 }[i / phrase] * period),
               "DI comp disagrees with the wet edit");

    auto blended = song;
    auto retry = song;
    retry.loop = { 500, 500 + period };
    expect(retry.reviewPass(session.id, 4, ProjectClip::Review::favorite) && retry.prepareRetry(0).wasOk()
        && retry.save().wasOk() && RecordingProject::load(song.folder.getChildFile("project.json"), retry).wasOk(),
           "Cannot reopen rated loop retry");
    for (const auto& track : retry.tracks)
        for (const auto& clip : track.clips)
            expect(clip.mute && (clip.review == ProjectClip::Review::favorite) == (clip.pass == 4),
                   "Retry lost a pass or a linked favorite");
    expect(!song.tracks.front().clips.front().mute, "Preparing retry changed the saved source selection");
    blended.phraseFadeMs = 5;
    const auto manifest = song.folder.getChildFile("project.json");
    expect(blended.save().wasOk() && RecordingProject::load(manifest, blended).wasOk() && blended.phraseFadeMs == 5
        && blended.tracks[0].clips == song.tracks[0].clips && song.save().wasOk(), "Crossfade recall changed an edit");
    auto blendedReader = openProjectTracks(blended, status);
    juce::AudioBuffer<float> transitions(6, period);
    expect(blendedReader && blendedReader->read(transitions.getArrayOfWritePointers(), 6, 500, period), "Cannot read crossfades");
    auto wet = AudioFilePlayer::openReader(take.wetFile());
    juce::AudioBuffer<float> processed(2, 4 * period);
    expect(wet && wet->read(&processed, 0, 4 * period, 0, true, true), "Cannot read original wet source");
    for (int i = 0; i < period; ++i)
    {
        const auto section = i / phrase;
        const auto index = [&](int part) { return std::array { 1, 3, 0 }[part] * period + i; };
        const auto expected = [&](const juce::AudioBuffer<float>& source)
        {
            const auto current = source.getSample(0, index(section));
            if (section == 0 || i % phrase >= 240)
                return current;
            return std::lerp(source.getSample(0, index(section - 1)), current, (i % phrase) / 239.0f);
        };
        expect(std::abs(transitions.getSample(3, i) - expected(raw)) < 1e-6f
            && std::abs(transitions.getSample(1, i) - expected(processed)) < 1e-6f, "Linked phrase fade diverged");
    }
    expect(exportProjectStems(song, song.folder, {}, {}, { false, {}, false, 100, true }).wasOk(),
           "Cannot export muted DI stems");
    auto stem = AudioFilePlayer::openReader(song.folder.getChildFile("Composite DI Stems/02 Lead DI.wav"));
    juce::AudioBuffer<float> delivery(1, period + 500 + 4800);
    expect(stem && stem->usesFloatingPointData && stem->numChannels == 1 && stem->lengthInSamples == delivery.getNumSamples()
        && stem->read(&delivery, 0, delivery.getNumSamples(), 0, true, false), "DI export changed format or origin");
    for (int i = 0; i < delivery.getNumSamples(); ++i)
        expect(delivery.getSample(0, i) == (i >= 500 && i < period + 500 ? assembled.getSample(0, i - 500) : 0.0f),
               "DI export lost unity gain or padding");

    // Build an independent reference directly from the three source ranges and process it in one pass.
    juce::AudioBuffer<float> reference(1, period);
    for (int i = 0; i < 3; ++i)
        reference.copyFrom(0, i * phrase, raw, 0, std::array { 1, 3, 0 }[i] * period + i * phrase, phrase);
    const auto referenceFile = song.folder.getChildFile("Reference.wav");
    juce::WavAudioFormat wav;
    const auto options = juce::AudioFormatWriterOptions{}.withSampleRate(rate).withNumChannels(1).withBitsPerSample(24);
    expect(writeAudioFile(referenceFile, wav, options, [&](auto& writer)
    {
        return writer.writeFromAudioSampleBuffer(reference, 0, period) ? juce::Result::ok() : juce::Result::fail("Reference failed");
    }).wasOk(), "Cannot write independent reference");
    Processor processor;
    juce::MemoryBlock archived;
    processor.getStateInformation(archived);
    const auto rig = processor.decodeReampRig(archived);
    expect(rig.has_value(), "Cannot decode continuous reamp rig");
    const Recorder::Take flat { song.folder, period, rate };
    const auto actual = reampProjectInput(flat, file, song.folder, *rig, false);
    const auto expected = reampProjectInput(flat, referenceFile, song.folder, *rig, false);
    expect(actual.status.wasOk() && expected.status.wasOk(), actual.status.getErrorMessage() + expected.status.getErrorMessage());
    expect(actual.folder.getChildFile("Reamped.wav").hasIdenticalContentTo(expected.folder.getChildFile("Reamped.wav")),
           "Continuous composite reamp differed from one uninterrupted render");
    song.decodeRig = [&](const juce::MemoryBlock& data) -> std::shared_ptr<ReampRig>
    {
        if (auto snapshot = processor.decodeReampRig(data))
            return std::make_shared<ReampRig>(std::move(*snapshot));
        return {};
    };
    constexpr int wah = static_cast<int>(Param::wahPosition);
    const std::array movements { TakeAutomationEvent { 10, wah, 0.1f, false },
        TakeAutomationEvent { period - 11, wah, 0.2f, false }, TakeAutomationEvent { period + 17, wah, 0.3f, false },
        TakeAutomationEvent { 3 * period, wah, 0.4f, false } };
    expect(take.rigFileForSave().replaceWithData(archived.getData(), archived.getSize())
        && writeTakeAutomation(take.automationFile(), movements).wasOk(), "Cannot stage recorded pedals");
    const auto replayed = reampCompositeExpression(song, 1, rendered, file, song.folder, *rig);
    std::vector<TakeAutomationEvent> rebased;
    expect(replayed.status.wasOk() && readTakeAutomation(Recorder::Take { replayed.folder }.automationFile(), period, rebased).wasOk(),
           "Cannot replay the pedal timeline: " + replayed.status.getErrorMessage());
    std::erase_if(rebased, [](const auto& event) { return event.parameter != wah || event.duplicate; });
    expect(rebased.size() == 5 && rebased[0].frame == 0 && rebased[0].value == 0.2f && rebased[1].frame == 17
        && rebased[2].frame == phrase && rebased[2].value == 0.4f && rebased[3].frame == 2 * phrase && rebased[3].value == 0.1f
        && rebased[4].frame == period - 11, "Pedal changes did not follow the 2, 4, 1 phrase order");
    auto missing = original;
    missing.tracks[1].clips[0].asset = "audio/missing.wav";
    expect(missing.promotePhrase(session.id, 1, { 500, 4500 }).failed() && missing.tracks[0].clips == original.tracks[0].clips,
           "Missing linked audio partially changed the comp");
    auto locked = original;
    locked.tracks[0].clips[0].locked = true;
    expect(!song.preservesLocks(locked), "Comp edit bypassed a lock");
}

/// Simulate an abrupt shutdown after checkpointed WAV headers were written but before the project was saved.
void projectRecovery(const juce::File& root)
{
    RecordingProject project;
    project.folder = root.getChildFile("Recovery Session");
    project.name = "Recovery Session";
    ProjectTrack guitar, mic;
    guitar.name = "Guitar";
    guitar.role = ProjectTrackRole::guitar;
    mic.name = "Second input";
    mic.role = ProjectTrackRole::inputTwo;
    project.tracks = { guitar, mic };
    project.recordingOffset = 400;
    const auto interrupted = project.folder.getChildFile("takes/Interrupted Capture");
    expect(interrupted.createDirectory().wasOk() && project.save().wasOk(), "Could not create the recovery fixture");
    ProjectRecording placement;
    placement.projectId = project.id;
    placement.primaryTrack = guitar.id;
    placement.secondaryTrack = mic.id;
    placement.start = 73;
    placement.sampleRate = rate;
    placement.offset = -109;
    placement.wetLatency = 19;
    placement.dual = true;
    const Recorder::Take original { interrupted };
    expect(original.projectJournalFile().replaceWithText(placement.serialize()), "Could not write the placement fixture");
    const auto originalDry = interrupted.getChildFile("Dry DI.partial.wav");
    fixture(originalDry, rate, 1, 331);
    fixture(interrupted.getChildFile("Processed.partial.wav"), rate, 2, 313);
    fixture(interrupted.getChildFile("Microphone.partial.wav"), rate, 1, 299);
    const auto oldSize = originalDry.getSize();

    RecordingProject reopened;
    expect(RecordingProject::load(project.folder.getChildFile("project.json"), reopened).wasOk(), "Could not reopen the recovery project");
    const auto interruptedTakes = findProjectRecoveries(reopened);
    expect(interruptedTakes.size() == 1 && interruptedTakes.front().recording.id == placement.id, "The journal was not discovered");
    juce::String warning;
    auto copy = reopened;
    const auto copyResult = recoverProjectCopy(copy, interruptedTakes.front(), warning);
    expect(warning.contains("299 common frames") && warning.contains("Dry DI retained only in the original from frame 299 through 330")
           && warning.contains("Processed retained only in the original from frame 299 through 312"),
           "Recovery did not identify longer checkpoint tails: " + warning);
    expect(copyResult.wasOk() && copy.folder != reopened.folder && copy.id != reopened.id && copy.tracks.size() == 3
        && copy.resolveAsset(copy.tracks[2].clips.front().asset).existsAsFile() && originalDry.getSize() == oldSize
        && findProjectRecoveries(reopened).size() == 1, "Could not reopen an isolated recovered copy: " + copyResult.getErrorMessage());
    auto wrongProject = reopened;
    wrongProject.id = juce::Uuid().toString();
    expect(recoverProjectRecording(wrongProject, interruptedTakes.front(), warning).failed(), "A journal was accepted by another project");
    const auto result = recoverProjectRecording(reopened, interruptedTakes.front(), warning);
    expect(result.wasOk(), result.getErrorMessage());
    const auto& wet = reopened.tracks[0].clips.front();
    const auto& dry = reopened.tracks[2].clips.front();
    const auto& second = reopened.tracks[1].clips.front();
    expect(wet.start == 0 && wet.offset == 55 && wet.length == 244 && dry.offset == 36 && second.offset == 36
           && dry.length == 263 && second.length == 263, "Recovery ignored the saved offset or common durable frame count");
    expect(originalDry.getSize() == oldSize && original.projectJournalFile().existsAsFile(),
           "Recovery modified an original checkpoint or removed its journal before save");
    expect(reopened.save().wasOk() && findProjectRecoveries(reopened).empty(), "Recovered take was offered again");
    expect(recoverProjectRecording(reopened, interruptedTakes.front(), warning).wasOk() && reopened.tracks[0].clips.size() == 1,
           "Repeating recovery duplicated the arrangement clips");
}

/// Recovery must use the journal's input list and clock even when the first file is
/// damaged or belongs to another rate. Unrequested files cannot shorten the other lanes.
void isolatedRecovery(const juce::File& root)
{
    for (const auto& scenario : { "Wrong rate", "Second rig", "Vocal only", "Unrelated", "Stale checkpoint" })
    {
        RecordingProject project;
        project.name = scenario;
        project.folder = root.getChildFile("Recovery " + project.name);
        ProjectTrack lead, extra;
        lead.name = "Lead";
        lead.role = ProjectTrackRole::guitar;
        extra.name = "Extra";
        const bool secondRig = project.name == "Second rig";
        extra.role = secondRig ? ProjectTrackRole::bass : ProjectTrackRole::inputTwo;
        project.tracks = { lead, extra };
        ProjectRecording journal;
        journal.primaryTrack = lead.id;
        journal.projectId = project.id;
        journal.dual = true;
        journal.sampleRate = rate;
        if (secondRig)
        {
            journal.secondRigStem = 0;
            journal.additionalTracks.push_back(extra.id);
        }
        else
            journal.secondaryTrack = extra.id;

        const Recorder::Take take { project.folder.getChildFile("takes/Aborted") };
        expect(take.folder.createDirectory().wasOk() && project.save().wasOk()
               && take.projectJournalFile().replaceWithText(journal.serialize()), "Cannot create recovery source");
        if (project.name == "Wrong rate")
            fixture(take.folder.getChildFile("Dry DI.partial.wav"), 44100, 1, 850);
        if (secondRig)
            fixture(take.secondRigFile(true), rate, 2, 1024);
        else if (project.name == "Stale checkpoint")
        {
            fixture(take.microphoneFile(), rate, 1, 1024);
            fixture(take.folder.getChildFile("Microphone.partial.wav"), 44100, 1, 300);
        }
        else
            fixture(take.folder.getChildFile("Microphone.partial.wav"), rate, 1, 1024);
        if (project.name == "Unrelated")
        {
            fixture(take.folder.getChildFile("Processed.partial.wav"), rate, 2, 1024);
            fixture(take.folder.getChildFile("Practice Mix.partial.wav"), rate, 2, 4);
            fixture(take.secondRigFile(true), rate, 2, 7);
        }

        const auto found = findProjectRecoveries(project);
        expect(found.size() == 1, "Cannot find surviving " + project.name);
        juce::String warning;
        const auto result = recoverProjectCopy(project, found.front(), warning);
        expect(result.wasOk() && project.tracks[1].clips.size() == 1 && project.tracks[1].clips.front().length == 1024
               && warning.contains("Dry DI unavailable from frame 0"), "Recovery failed for " + project.name + " " + result.getErrorMessage());
        expect(project.tracks.size() == 2 && (project.tracks.front().clips.empty() == (juce::String(scenario) != "Unrelated")),
               "An unavailable primary stream was placed");
    }
}

/// Verify callback mixing against offline rendering and exercise changes made after read-ahead is already buffered.
void liveMixer(RecordingProject project)
{
    auto stereoOnFirstTrack = project.tracks[1].clips[0];
    stereoOnFirstTrack.id = juce::Uuid().toString();
    project.tracks[0].clips.push_back(std::move(stereoOnFirstTrack));
    project.tracks[0].gainDb = -4.0f;
    project.tracks[0].pan = 0.25f;
    project.tracks[1].mute = true;
    project.tracks[1].clips.front().gainDb = 3.0f;

    ProjectPlayback playback;
    constexpr auto frames = 640;
    cueTracks(playback, project, 256);
    expect(playback.start(ProjectPlayback::Mode::audition), "Could not start live mixer playback");

    juce::AudioBuffer<float> output(2, frames + 8), expected(2, frames);
    const auto render = [&](float existingSignal = 0.0f)
    {
        const auto start = playback.position();
        output.clear();
        for (int channel = 0; channel < output.getNumChannels(); ++channel)
            for (int sample = 0; sample < output.getNumSamples(); ++sample)
                output.setSample(channel, sample, existingSignal);
        expect(playback.mix(output, 4, frames, ProjectPlayback::Mode::audition) == ProjectPlayback::Mix::rendered
               && playback.position() == start + frames, "Mixer edit changed the transport position");
        expect(output.getSample(0, 3) == existingSignal && output.getSample(1, frames + 4) == existingSignal,
               "The project mixer wrote outside its audio span");
        const auto reference = mix(project);
        expect(reference->read(&expected, 0, frames, start, true, true), "Could not read the offline mix reference");
    };
    const auto compare = [&](int first, float existingSignal = 0.0f)
    {
        for (int channel = 0; channel < 2; ++channel)
            for (int sample = first; sample < frames; ++sample)
                expect(std::abs(output.getSample(channel, sample + 4) - existingSignal - expected.getSample(channel, sample)) < 0.000002f,
                       "The live and offline mix differed after the faders settled");
    };

    render();
    compare(0);
    auto meters = playback.readMeters();
    expect(std::abs(meters.master.peak[0] - expected.getMagnitude(0, 0, frames)) < 0.000002f
           && std::abs(meters.master.rms[1] - expected.getRMSLevel(1, 0, frames)) < 0.000002f
           && meters.tracks[0].peak[0] > 0.05f && meters.tracks[1].peak[1] == 0.0f,
           "Playback meters did not reflect the actual mixed channels");

    project.tracks[1].mute = false;
    project.tracks[1].solo = true;
    project.tracks[1].gainDb = 12.0f;
    project.tracks[1].pan = -1.0f;
    playback.setMixerSettings(project.mixSettings());
    render();
    expect(std::abs(output.getSample(0, 4) - expected.getSample(0, 0)) > 0.2f,
           "The new fader targets stepped immediately instead of ramping");
    compare(480);
    meters = playback.readMeters();
    expect(meters.master.clipped && meters.tracks[1].clipped && meters.master.peak[0] >= 1.0f,
           "The live mixer missed a full-scale peak after unmuting buffered track audio");

    project.masterMute = true;
    playback.setMixerSettings(project.mixSettings());
    render(0.13f);
    compare(480, 0.13f);
    render(0.13f);
    compare(0, 0.13f);
    meters = playback.readMeters();
    expect(meters.master.rms[0] == 0.0f && meters.master.clipped && meters.tracks[1].rms[0] > 0.1f,
           "Master mute changed track metering, hid the clipping latch, or muted the live monitor");
    expect(project.save().wasOk(), "Could not save project master mute");
    RecordingProject reopened;
    expect(RecordingProject::load(project.folder.getChildFile("project.json"), reopened).wasOk() && reopened.masterMute,
           "Master mute was not restored with the project");
    const auto mutedMix = mix(reopened);
    expect(mutedMix->read(&expected, 0, frames, 256, true, true) && expected.getMagnitude(0, frames) == 0.0f,
           "Master mute did not apply to mixdown");
    const auto stemResult = exportProjectStems(reopened, reopened.folder);
    expect(stemResult.wasOk(), stemResult.getErrorMessage());
    const auto stem = AudioFilePlayer::openReader(reopened.folder.getChildFile("Mixer Session Stems/02 Backing.wav"));
    expect(stem && stem->read(&expected, 0, frames, 256, true, true) && expected.getMagnitude(0, frames) > 0.1f,
           "Pre-master stem export was silenced by the master mute");
}

/// Check the master ceiling across callback sizes and the output of the offline region renderer.
void masterProtection(const RecordingProject& fixture)
{
    auto project = fixture;
    project.folder = fixture.folder.getSiblingFile("Master Protection Session");
    project.name = "Master Protection Session";
    expect(fixture.folder.copyDirectoryTo(project.folder), "Could not prepare the protection project");
    project.tracks = { fixture.tracks[1] };
    project.tracks.front().pan = 0.0f;
    project.tracks.front().gainDb = 6.0f;
    project.masterGainDb = 12.0f;
    project.masterProtection = { true, -9.0f };
    expect(project.save().wasOk(), "Could not save the project master protection");
    RecordingProject loaded;
    const auto manifest = project.folder.getChildFile("project.json");
    expect(RecordingProject::load(manifest, loaded).wasOk()
           && loaded.masterProtection == project.masterProtection, "Master limiter settings did not round trip");
    auto malformed = juce::JSON::parse(manifest.loadFileAsString());
    expect(int(malformed["schema"]) == 4, "The protected mix used an old manifest version");
    malformed.getDynamicObject()->removeProperty("masterProtection");
    const auto missing = project.folder.getChildFile("Missing master settings.json");
    expect(missing.replaceWithText(juce::JSON::toString(malformed)) && RecordingProject::load(missing, loaded).failed(),
           "A protected manifest could silently lose the master limiter");
    malformed.getDynamicObject()->setProperty("schema", 3);
    const auto legacy = project.folder.getChildFile("Legacy master settings.json");
    expect(legacy.replaceWithText(juce::JSON::toString(malformed)) && RecordingProject::load(legacy, loaded).wasOk()
           && loaded.masterProtection == ProjectMasterProtection {}, "An older project unexpectedly enabled protection");

    constexpr int frames = 3701;
    const ProjectLoop range { 512, 512 + frames };
    const auto file = project.folder.getChildFile("Protected region.wav");
    expect(exportProjectMix(project, file, 32, {}, range).wasOk(), "Protected stereo render failed");
    auto exported = AudioFilePlayer::openReader(file);
    juce::AudioBuffer<float> offline(2, frames), raw(2, frames), live(2, frames);
    auto source = mix(project);
    expect(exported && exported->lengthInSamples == frames && exported->read(&offline, 0, frames, 0, true, true)
           && source->read(&raw, 0, frames, range.start, true, true), "Could not read the protected and unprotected references");
    const auto ceiling = juce::Decibels::decibelsToGain(project.masterProtection.ceilingDb);
    expect(raw.getMagnitude(0, 0, frames) > 1.0f && offline.getMagnitude(0, frames) <= ceiling + 0.000001f,
           "The project limiter failed to cap an overloaded master");

    ProjectPlayback playback;
    cueTracks(playback, project, range.start);
    expect(playback.start(ProjectPlayback::Mode::audition), "Could not start protected playback");
    constexpr float existingMonitor = 0.23f;
    for (int channel = 0; channel < live.getNumChannels(); ++channel)
        juce::FloatVectorOperations::fill(live.getWritePointer(channel), existingMonitor, frames);
    constexpr std::array<int, 4> chunks { 311, 959, 2048, 383 };
    int offset = 0;
    for (const auto count : chunks)
    {
        expect(playback.mix(live, offset, count, ProjectPlayback::Mode::audition) == ProjectPlayback::Mix::rendered,
               "The master limiter interrupted the arrangement");
        offset += count;
    }
    expect(offset == frames && playback.position() == range.end, "Protection changed the playhead or rendered range");
    for (int i = 0; i < frames; ++i)
    {
        const auto rawL = raw.getSample(0, i), rawR = raw.getSample(1, i);
        const auto outL = offline.getSample(0, i), outR = offline.getSample(1, i);
        expect(std::abs(live.getSample(0, i) - existingMonitor - outL) < 0.00001f
               && std::abs(live.getSample(1, i) - existingMonitor - outR) < 0.00001f,
               "Protected playback and export differ, or protection affected the separate live monitor");
        expect(std::abs(rawL * outR - rawR * outL) < 0.000002f, "Protection changed the stereo image");
    }
    const auto meters = playback.readMeters();
    expect(meters.master.gainReductionDb > 0.1f && !meters.master.clipped && meters.master.peak[0] <= ceiling + 0.000001f,
           "The master meter did not show protected playback and limiter reduction");

    project.masterProtection.ceilingDb = -18.0f;
    playback.setMixerSettings(project.mixSettings());
    juce::AudioBuffer<float> toggled(2, 512);
    toggled.clear();
    expect(playback.mix(toggled, 0, 512, ProjectPlayback::Mode::audition) == ProjectPlayback::Mix::rendered
           && toggled.getMagnitude(0, 512) <= juce::Decibels::decibelsToGain(-18.0f) + 0.000001f,
           "A lower live ceiling did not take effect on the first block");
    project.masterProtection.enabled = false;
    playback.setMixerSettings(project.mixSettings());
    const auto bypassStart = playback.position();
    toggled.clear();
    expect(playback.mix(toggled, 0, 512, ProjectPlayback::Mode::audition) == ProjectPlayback::Mix::rendered
           && source->read(&raw, 0, 512, bypassStart, true, true)
           && std::abs(toggled.getSample(0, 0)) < std::abs(raw.getSample(0, 0)) * 0.5f
           && std::abs(toggled.getSample(0, 511) - raw.getSample(0, 511)) < 0.000001f,
           "Bypassing protection skipped its transition or changed the settled signal");

    project.masterProtection = { true, -18.0f };
    expect(exportProjectStems(project, project.folder, {}, range).wasOk(), "Pre-master export failed with protection active");
    const auto stem = AudioFilePlayer::openReader(project.folder.getChildFile("Master Protection Session Stems/01 Backing.wav"));
    expect(stem && stem->lengthInSamples == frames && stem->read(&raw, 0, frames, 0, true, true)
           && raw.getMagnitude(0, frames) > 0.4f, "The stem inherited master protection or the master fader");

    project.masterProtection = { false, -1.0f, 300.0f, 6000.0f };
    expect(project.save().wasOk() && RecordingProject::load(manifest, loaded).wasOk()
           && loaded.masterProtection == project.masterProtection, "Master cut filters did not survive reopening a project");
    const auto filtered = project.folder.getChildFile("Filtered.wav");
    const auto bypassed = project.folder.getChildFile("Filters bypassed.wav");
    ProjectMixExportOptions delivery;
    delivery.tailMilliseconds = 50;
    expect(exportProjectMix(project, filtered, 32, {}, range, delivery).wasOk(), "Filtered mix export failed");
    delivery.tailMilliseconds = 0;
    delivery.includeMasterEffects = false;
    expect(exportProjectMix(project, bypassed, 32, {}, range, delivery).wasOk(), "Bypassed mix export failed");
    auto filteredAudio = AudioFilePlayer::openReader(filtered);
    auto bypassedAudio = AudioFilePlayer::openReader(bypassed);
    juce::AudioBuffer<float> decay(2, 480);
    expect(filteredAudio && bypassedAudio && filteredAudio->read(&offline, 0, frames, 0, true, true)
           && filteredAudio->read(&decay, 0, decay.getNumSamples(), frames, true, true)
           && decay.getMagnitude(0, decay.getNumSamples()) > 0.001f
           && bypassedAudio->read(&raw, 0, frames, 0, true, true), "Could not verify master filters and their tail");
    playback.stop();
    cueTracks(playback, project, range.start);
    expect(playback.start(ProjectPlayback::Mode::audition), "Could not audition the filtered project");
    live.clear();
    expect(playback.mix(live, 0, frames, ProjectPlayback::Mode::audition) == ProjectPlayback::Mix::rendered
           && std::abs(raw.getSample(0, 0) - offline.getSample(0, 0)) > 0.001f, "The master filters did not change the signal");
    for (int channel = 0; channel < 2; ++channel)
        for (int frame = 0; frame < frames; ++frame)
            expect(std::abs(live.getSample(channel, frame) - offline.getSample(channel, frame)) < 0.00001f,
                   "The offline master filters differed from playback");
}

/// Decode a saved rig without recalling it, then use it to render a numbered input stem.
void projectInputReamp(const juce::File& projectRoot)
{
    Processor processor;
    processor.setLocalTempo(98.0);
    processor.setPresetName("Saved track lead");
    auto* gain = processor.automation().getParameter(parameters[index(Param::input)].id);
    expect(gain != nullptr, "Could not find the fixture rig's input gain");
    gain->setValueNotifyingHost(gain->convertTo0to1(3.0f));
    juce::MemoryBlock archived;
    processor.getStateInformation(archived);

    processor.setLocalTempo(144.0);
    processor.setPresetName("Current Studio rig");
    gain->setValueNotifyingHost(gain->convertTo0to1(-6.0f));
    juce::MemoryBlock before, after;
    processor.getStateInformation(before);
    const auto decoded = processor.decodeReampRig(archived);
    processor.getStateInformation(after);
    expect(decoded && decoded->tempo == 98.0 && std::abs(param(decoded->primary, Param::input) - 3.0f) < 0.00001f
           && before == after && processor.displayTempo() == 144.0 && !processor.decodeReampRig({}),
           "Decoding the archived rig changed Studio or ignored saved settings");

    const auto folder = projectRoot.getChildFile("Project input reamp");
    Recorder::Take take { folder.getChildFile("Wide Take"), 4800, rate };
    expect(take.folder.createDirectory().wasOk(), "Could not create a numbered input reamp fixture");
    const auto input = take.additionalInputFile(0);
    fixture(input, rate, 1, static_cast<int>(take.frames));
    expect(reampProjectInput(take, input, folder, *decoded, true).status.failed(),
           "Original guitar automation was applied to a different input stem");
    float progress = 0.0f;
    const auto onProgress = [&](float next)
    {
        expect(next >= progress && next <= 1.0f, "Reamp progress moved backwards or exceeded 100 percent");
        progress = next;
    };
    const ExportControl cancel { [&] { return progress > 0.02f; }, onProgress };
    const auto canceled = reampProjectInput(take, input, folder, *decoded, false, cancel);
    expect(canceled.status.getErrorMessage() == "Reamp canceled." && canceled.folder == juce::File {}
           && folder.getNumberOfChildFiles(juce::File::findDirectories) == 1 && input.existsAsFile(),
           "Canceling a reamp left rendered output or changed the source take");
    progress = 0.0f;
    const auto rendered = reampProjectInput(take, input, folder, *decoded, false, { {}, onProgress });
    expect(rendered.status.wasOk() && progress == 1.0f && !take.dryFile().exists() && input.existsAsFile(),
           "Reamping the numbered input did not keep its source or required the original Dry DI");
    const auto reader = AudioFilePlayer::openReader(rendered.folder.getChildFile("Reamped.wav"));
    juce::AudioBuffer<float> output(2, 1024);
    expect(reader && reader->numChannels == 2 && reader->lengthInSamples == take.frames + rate * reampTailSeconds
           && reader->read(&output, 0, 1024, 0, true, true) && output.getMagnitude(0, 1024) > 0.001f,
           "The archived rig did not produce the expected stereo render and tail");

    fixture(take.dryFile(), rate, 1, static_cast<int>(take.frames));
    TakeRoutingEvent bypass;
    bypass.chain = decoded->playback.chain;
    bypass.bypass = true;
    bypass.tempo = decoded->tempo;
    expect(writeTakeAutomation(take.automationFile(), {}, std::array { bypass }).wasOk(),
           "Could not prepare the archived take's recorded routing change");
    const auto originalRig = processor.decodeReampRig(archived, true);
    expect(originalRig.has_value(), "Could not decode the original rig for automation replay");
    const auto automated = reampProjectInput(take, take.dryFile(), folder, *originalRig, true);
    expect(automated.status.wasOk(), automated.status.getErrorMessage());
    auto replay = AudioFilePlayer::openReader(automated.folder.getChildFile("Reamped.wav"));
    auto dry = AudioFilePlayer::openReader(take.dryFile());
    juce::AudioBuffer<float> expected(1, 1024);
    expect(replay && dry && replay->read(&output, 0, 1024, 0, true, true) && dry->read(&expected, 0, 1024, 0, true, false),
           "Could not compare the archived automation render with the original audio");
    for (int i = 0; i < expected.getNumSamples(); ++i)
        expect(std::abs(output.getSample(0, i) - expected.getSample(0, i)) < 0.000001f
               && output.getSample(0, i) == output.getSample(1, i), "Archived automation did not restore the bypass path at the first sample");
    processor.getStateInformation(after);
    expect(before == after, "Rendering an archived track rig changed the live Studio state");
}

/// Move an exported project, remove its sources, then reopen its audio, saved rig, and automation.
void portableProject(const RecordingProject& fixtureProject)
{
    auto project = fixtureProject;
    const auto root = project.folder.getParentDirectory();
    project.folder = root.getChildFile("Original portable session");
    expect(fixtureProject.folder.copyDirectoryTo(project.folder), "Could not create the portability fixture");

    const auto take = project.folder.getChildFile("takes/Portable take");
    expect(take.createDirectory().wasOk(), "Could not create a saved take folder");
    auto& track = project.tracks.front();
    auto& clip = track.clips.front();
    const auto originalAudio = project.resolveAsset(clip.asset);
    expect(originalAudio.copyFileTo(take.getChildFile("Processed.wav"))
           && originalAudio.copyFileTo(take.getChildFile("Dry DI.wav")), "Could not create portable take WAVs");
    clip.asset = "takes/Portable take/Processed.wav";
    track.rig = "takes/Portable take/Rig.ct";
    const auto rigFile = take.getChildFile("Rig.ct");
    const auto ir = root.getChildFile("External cabinet.wav");
    fixture(ir, rate, 1, 128);
    {
        Processor processor;
        juce::MemoryBlock data;
        processor.getStateInformation(data);
        const auto xml = juce::AudioProcessor::getXmlFromBinary(data.getData(), static_cast<int>(data.getSize()));
        expect(xml != nullptr, "Could not serialize a rig for portability testing");
        xml->setAttribute("cabinet", ir.getFullPathName());
        juce::AudioProcessor::copyXmlToBinary(*xml, data);
        expect(rigFile.replaceWithData(data.getData(), data.getSize()), "Could not save a rig with an external IR");
    }
    const std::array events { TakeAssetEvent { 16, Slot::cabinet, ir, {}, ir.getSize(), ir.getLastModificationTime() } };
    expect(writeTakeAutomation(take.getChildFile("Rig Automation.json"), {}, {}, events).wasOk()
           && project.save().wasOk(), "Could not save project with an automation IR");
    const auto draft = root.getChildFile("Portable draft");
    expect(exportPortableProject(project, draft, false).failed() && !draft.exists(),
           "An external asset was copied without permission, or the partial folder survived");

    float progress = 0.0f;
    const ExportControl cancel { [&] { return progress > 0.10f; }, [&](float value) { progress = value; } };
    const auto partial = root.getChildFile("Portable canceled");
    expect(exportPortableProject(project, partial, true, cancel).getErrorMessage() == "Export canceled."
           && progress > 0.10f && !partial.exists(), "A canceled copy published a partial project");

    const auto output = root.getChildFile("Portable export");
    const auto exported = exportPortableProject(project, output, true);
    expect(exported.wasOk(), exported.getErrorMessage());
    expect(exportPortableProject(project, output, true).failed() && output.getChildFile("project.json").existsAsFile(),
           "Export replaced an existing project folder");
    const auto moved = root.getChildFile("Portable moved");
    expect(output.moveFileTo(moved) && project.folder.deleteRecursively() && ir.deleteFile(),
           "Could not isolate the moved project from its sources");

    RecordingProject loaded;
    expect(RecordingProject::load(moved.getChildFile("project.json"), loaded).wasOk()
           && loaded.id == project.id && loaded.createdAtMs == project.createdAtMs && loaded.modifiedAtMs >= project.modifiedAtMs
           && loaded.tracks.front().clips.front().asset == clip.asset
           && loaded.resolveAsset("takes/Portable take/Dry DI.wav").existsAsFile(),
           "The relocated manifest or original DI counterpart was lost");
    const auto reopened = mix(loaded);
    juce::AudioBuffer<float> audio(2, 256);
    expect(reopened->read(&audio, 0, 256, 0, true, true) && audio.getMagnitude(0, 256) > 0.1f,
           "Audio in the relocated project could not play");

    const auto copiedRig = loaded.resolveAsset(track.rig);
    juce::MemoryBlock data;
    expect(readRigSnapshot(copiedRig, data).wasOk(), "The moved rig could not resolve its cabinet IR");
    const auto xml = juce::AudioProcessor::getXmlFromBinary(data.getData(), static_cast<int>(data.getSize()));
    expect(xml != nullptr, "The relocated rig payload was not readable");
    const auto bundled = juce::File(xml->getStringAttribute("cabinet"));
    expect(bundled.isAChildOf(moved) && bundled.existsAsFile(), "The moved rig retained a source machine path");
    auto processor = std::make_unique<Processor>();
    expect(processor->importPresetFile(copiedRig), "The moved project rig could not be restored by the preset loader");
    waitFor([&] { return !processor->assetStatus(Slot::cabinet).loading; }, "The packaged cabinet IR did not finish loading");
    expect(processor->assetStatus(Slot::cabinet).custom, "The packaged cabinet IR did not load as a custom impulse");

    std::vector<TakeAutomationEvent> automation;
    std::vector<TakeAssetEvent> assets;
    const auto sidecar = copiedRig.getSiblingFile("Rig Automation.json");
    expect(readTakeAutomation(sidecar, rate, automation, nullptr, &assets).wasOk()
           && assets.size() == 1 && assets.front().source == bundled && assets.front().sourceMatches(),
           "The moved take lost its original automation IR");
    expect(bundled.setLastModificationTime(juce::Time::getCurrentTime() - juce::RelativeTime::days(2))
           && assets.front().sourceMatches(), "Portable automation depended on the source timestamp");
    const auto clone = root.getChildFile("Portable copied again");
    expect(exportPortableProject(loaded, clone, false).wasOk(), "Existing packaged assets required permission to copy again");

    std::vector<unsigned char> changed(static_cast<std::size_t>(bundled.getSize()), 0);
    expect(bundled.replaceWithData(changed.data(), changed.size()) && !assets.front().sourceMatches()
           && readRigSnapshot(copiedRig, data).failed(), "A modified packaged asset passed content validation");
    auto unsafe = juce::AudioProcessor::getXmlFromBinary(data.getData(), static_cast<int>(data.getSize()));
    expect(unsafe != nullptr, "Could not create a portable path-validation fixture");
    unsafe->setAttribute("portableAssets", 1);
    unsafe->setAttribute("cabinet", "assets/../../External cabinet.wav");
    juce::AudioProcessor::copyXmlToBinary(*unsafe, data);
    expect(copiedRig.replaceWithData(data.getData(), data.getSize()) && readRigSnapshot(copiedRig, data).failed(),
           "A portable rig escaped its asset directory");
}

/** Exercise the 30-minute capture limit and verify aligned float WAVs through project save and reload.
    @param folder Disposable storage for the test project and its WAVs.
    @param finalizationTimeout Maximum time to wait for durable WAV publication after the last block.
*/
void longRecording(const juce::File& folder, std::chrono::seconds finalizationTimeout)
{
    constexpr int sampleRate = 96000;
    constexpr int frames = sampleRate * 60 * 30;
    constexpr int blockSize = 4096;
    constexpr int blocksPerBatch = 10;
    const auto sample = [](int frame)
    {
        // Use a binary fraction so the written sample can be compared exactly after decoding.
        const auto value = (static_cast<std::uint32_t>(frame) * 2654435761u) >> 16;
        return 0.25f + static_cast<float>(value) / 262144.0f;
    };

    RecordingProject project;
    project.name = "Long capture";
    project.folder = folder;
    project.sampleRate = sampleRate;
    ProjectTrack guitar, stereoInput;
    guitar.role = ProjectTrackRole::guitar;
    guitar.name = "Guitar";
    stereoInput.role = ProjectTrackRole::stereoInputs;
    stereoInput.name = "Stereo input";
    stereoInput.inputFirst = 1;
    project.tracks = { guitar, stereoInput };
    const auto takes = folder.getChildFile("takes");
    expect(takes.createDirectory().wasOk(), "Could not create the long capture folder");

    ProjectRecording placement;
    placement.projectId = project.id;
    placement.primaryTrack = guitar.id;
    placement.additionalTracks = { stereoInput.id };
    placement.sampleRate = sampleRate;
    placement.dual = true;
    Recorder::StartOptions options;
    options.projectInput = guitar.inputRange();
    options.additionalInputs = { stereoInput.inputRange() };
    options.projectOverdub = true;
    options.projectJournal = placement.serialize();
    options.bitsPerSample = 32;
    Recorder recorder;
    recorder.prepare(sampleRate, 3, 2);
    expect(recorder.start(takes, std::move(options)), "Could not start the long capture");
    waitFor([&] { return recorder.state() == Recorder::State::recording; }, "Long capture did not open its stems");

    juce::AudioBuffer<float> audio(3, blockSize);
    RecordingWaveform::Preview preview;
    for (int first = 0; first < frames; first += blockSize)
    {
        for (int i = 0; i < blockSize; ++i)
        {
            const auto value = sample(first + i);
            audio.setSample(0, i, value);
            audio.setSample(1, i, value * 2.0f);
            audio.setSample(2, i, -value * 2.0f);
        }
        const auto capture = recorder.beginBlock(audio);
        const auto expected = std::min(blockSize, frames - first);
        expect(capture.projectFrames == expected, "Long capture stopped early or did not trim the final block");
        for (int i = 0; i < blockSize; ++i)
        {
            const auto value = audio.getSample(0, i);
            audio.setSample(0, i, value * 0.5f);
            audio.setSample(1, i, -value * 0.5f);
        }
        recorder.endBlock(audio);
        recorder.endProjectBlock(true);
        if (first / blockSize % blocksPerBatch != blocksPerBatch - 1 && first + expected != frames)
            continue;

        // Accelerate callback delivery in batches that fit the writer FIFO. The waveform advances after each disk write.
        const auto written = first + expected;
        std::this_thread::sleep_for(10ms);
        waitFor([&]
        {
            recorder.copyWaveformTo(preview);
            return preview.frames >= written || !Recorder::busy(recorder.state());
        }, "The writer did not drain the long capture batch", 30s);
        expect(preview.frames >= written, "Long capture ended at frame " + juce::String(preview.frames) + ". " + recorder.notice());
    }
    expect(recorder.beginBlock(audio).projectFrames == 0, "Recorder accepted audio beyond the 30-minute limit");
    std::cout << "All audio captured. Waiting for durable WAV publication." << std::endl;
    const auto finalizationSeconds = waitForSave(recorder, finalizationTimeout) / 1000.0;
    std::cout << "Durable WAV publication took " << finalizationSeconds << " seconds\n";
    expect(recorder.state() == Recorder::State::saved, recorder.notice());
    const auto take = recorder.latestTake().value();
    expect(take.frames == frames && recorder.notice().contains("30-minute limit")
           && preview.frames == frames && preview.bins.size() <= RecordingWaveform::capacity,
           "The long capture lost frames or exceeded the live waveform capacity");

    const auto verifyStem = [&](const juce::File& file, int channels, float scale)
    {
        const auto reader = AudioFilePlayer::openReader(file);
        expect(reader && reader->usesFloatingPointData && reader->sampleRate == sampleRate
               && reader->numChannels == static_cast<unsigned>(channels) && reader->lengthInSamples == frames,
               "Unexpected long stem format or duration in " + file.getFileName());
        juce::AudioBuffer<float> buffer(channels, blockSize);
        for (int first = 0; first < frames; first += blockSize)
        {
            const auto count = std::min(blockSize, frames - first);
            expect(reader->read(&buffer, 0, count, first, true, channels == 2), "Could not decode the long stem");
            const auto* left = buffer.getReadPointer(0);
            const auto* right = channels == 2 ? buffer.getReadPointer(1) : nullptr;
            for (int i = 0; i < count; ++i)
            {
                const auto value = sample(first + i) * scale;
                if (left[i] != value || (right != nullptr && right[i] != -value))
                    throw std::runtime_error("Unexpected sample in " + file.getFileName().toStdString()
                                             + " at frame " + std::to_string(first + i));
            }
        }
    };
    verifyStem(take.dryFile(), 1, 1.0f);
    verifyStem(take.wetFile(), 2, 0.5f);
    verifyStem(take.additionalInputFile(0), 2, 2.0f);
    expect(placeProjectRecording(project, placement, take).wasOk() && project.save().wasOk(),
           "Could not commit the 30-minute take to the project");
    RecordingProject reopened;
    expect(RecordingProject::load(folder.getChildFile("project.json"), reopened).wasOk()
           && reopened.tracks.size() == 3
           && std::ranges::all_of(reopened.tracks, [&](const auto& track)
           {
               return track.clips.size() == 1 && track.clips.front().start == 0 && track.clips.front().length == frames;
           }), "Reopening the project lost the aligned 30-minute clips");
    std::cout << "30-minute project capture passed at 96 kHz with " << frames << " verified frames per stem\n";
}

#if JUCE_LINUX
/// Simulate exhausted storage with a temporary process-local file size ceiling, leaving the volume untouched.
void writerFailure(const juce::File& root)
{
    RecordingProject project;
    project.name = "Last complete revision";
    project.folder = root.getChildFile("File quota");
    project.tracks.push_back({});
    project.tracks.front().name = "Lead";
    project.tracks.front().role = ProjectTrackRole::guitar;
    const auto takes = project.folder.getChildFile("takes");
    expect(takes.createDirectory().wasOk() && project.save().wasOk(), "Cannot prepare quota fixture");
    struct rlimit previous {};
    expect(getrlimit(RLIMIT_FSIZE, &previous) == 0, "Cannot read file limit");
    const auto handler = std::signal(SIGXFSZ, SIG_IGN);
    const auto restore = juce::ScopeGuard { [&]
    {
        setrlimit(RLIMIT_FSIZE, &previous);
        std::signal(SIGXFSZ, handler);
    } };
    const struct rlimit quota { 32768, previous.rlim_max };
    expect(handler != SIG_ERR && setrlimit(RLIMIT_FSIZE, &quota) == 0, "Cannot set fixture quota");
    auto draft = project;
    draft.name = "Interrupted revision";
    for (int i = 0; i < 512; ++i)
        draft.tracks.front().automation.points.push_back({ i, 0, 0, 0 });
    expect(draft.save().failed(), "Published a truncated manifest");
    RecordingProject loaded;
    expect(RecordingProject::load(project.folder.getChildFile("project.json"), loaded).wasOk() && loaded.name == project.name,
           "A metadata write failure lost the previous project");
    ProjectRecording placement;
    placement.projectId = project.id;
    placement.primaryTrack = project.tracks.front().id;
    placement.dual = true;
    placement.sampleRate = rate;
    Recorder recorder;
    recorder.prepare(rate, 1, 2);
    Recorder::StartOptions options;
    options.projectJournal = placement.serialize();
    options.projectOverdub = true;
    expect(recorder.start(takes, options), "Cannot start quota fixture");
    waitFor([&] { return recorder.state() == Recorder::State::recording; }, "Cannot open quota streams");
    juce::AudioBuffer<float> block(2, 4096);
    block.clear();
    for (int i = 0; i < 2; ++i)
    {
        recorder.beginBlock(block);
        recorder.endBlock(block);
        recorder.endProjectBlock(true);
    }
    recorder.stop();
    waitFor([&] { return !Recorder::busy(recorder.state()); }, "Writer did not stop on a short write");
    expect(recorder.state() == Recorder::State::failed && !recorder.latestTake() && recorder.notice().contains("Processed.partial.wav"),
           "Partial pair was published or unnamed: " + recorder.notice());
    const auto recovered = findProjectRecoveries(project);
    expect(recovered.size() == 1 && recovered.front().recording.id == placement.id, "No recoverable DI after write failure");
    expect(setrlimit(RLIMIT_FSIZE, &previous) == 0, "Cannot restore fixture quota");
    juce::String warning;
    const auto status = recoverProjectCopy(loaded, recovered.front(), warning);
    expect(status.wasOk() && warning.contains("Processed unavailable from frame 0") && loaded.folder != project.folder
        && loaded.tracks.size() == 2 && loaded.tracks[1].mute && !loaded.tracks[1].clips.empty(),
        "Cannot reopen surviving DI in a separate muted lane: " + status.getErrorMessage());
}
#endif

/// Pace the real standalone processor from a test clock while a separate worker bounces a
/// snapshot. Sample the disk queue and copy writer peaks between calls, outside the timed DSP.
/// The wall-clock deadline count describes this process only. No device or editor is opened.
/// @param sustained Stream a minute of independent WAVs and repeat the bounce during capture.
void overdubLoad(const juce::File& root, int count, bool sustained = false)
{
    using Clock = std::chrono::steady_clock;
    constexpr int period = 128;
    const int frames = (sustained ? 60 : 2) * rate, blocks = frames / period;
    const auto budget = 1.0e6 * period / rate;
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    Processor processor;
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    expect(processor.selectFactoryPreset(0), "Cannot prepare the monitoring rig");
    processor.setMonitorMuted(false);
    processor.prepareToPlay(rate, period);
    auto& playback = *processor.standaloneProjectPlayback();
    auto& recorder = *processor.standaloneRecorder();

    RecordingProject song;
    song.name = juce::String(count) + " playback tracks";
    song.folder = root.getChildFile(song.name);
    song.trackLimit = RecordingProject::maximumTrackLimit;
    const auto takes = song.folder.getChildFile("takes");
    expect(takes.createDirectory().wasOk() && song.folder.getChildFile("audio").createDirectory().wasOk(),
           "Cannot create overdub load fixture");
    for (int i = 0; i < count; ++i)
    {
        auto& lane = song.tracks.emplace_back();
        lane.name = "Playback " + juce::String(i + 1);
        lane.gainDb = -30;
        auto& clip = lane.clips.emplace_back();
        clip.asset = "audio/" + lane.name + ".wav";
        clip.length = frames;
        fixture(song.folder.getChildFile(clip.asset), rate, 2, frames);
    }
    auto& guitar = song.tracks.emplace_back();
    guitar.name = "Overdub";
    guitar.role = ProjectTrackRole::guitar;
    ProjectRecording placement;
    placement.projectId = song.id;
    placement.primaryTrack = guitar.id;
    placement.sampleRate = rate;
    placement.dual = true;
    Recorder::StartOptions options;
    options.projectInput = guitar.inputRange();
    options.projectOverdub = options.alignProcessed = true;
    options.bitsPerSample = song.captureBits = 32;
    options.projectFrameLimit = frames;
    options.projectJournal = placement.serialize();
    processor.getStateInformation(options.rigState);
    expect(song.save().wasOk(), "Cannot save load fixture");
    const auto openStart = Clock::now();
    expect(RecordingProject::load(song.folder.getChildFile("project.json"), song).wasOk(), "Cannot reopen load fixture");
    cueTracks(playback, song, 0);
    const auto readyMs = std::chrono::duration<double, std::milli>(Clock::now() - openStart).count();
    playback.setInputMonitor(song.inputMonitorMix(std::array { count }));
    juce::AudioBuffer<float> block(2, period);
    juce::MidiBuffer midi;
    block.clear();
    checkedBlock(processor, block, midi);
    expect(playback.start(ProjectPlayback::Mode::overdub) && recorder.start(takes, options), "Cannot start load capture");
    waitFor([&] { return recorder.state() == Recorder::State::recording; }, "Capture failed to open");

    const auto output = song.folder.getChildFile("Concurrent.wav");
    std::atomic<int> progress { 0 };
    int completedExports = 0;
    auto bounce = std::async(std::launch::async, [snapshot = song, output, &progress, &recorder, &completedExports, sustained]
    {
        const ExportControl control { {}, [&](float) { ++progress; } };
        if (const auto result = exportProjectMix(snapshot, output, 32, control); result.failed())
            return result;
        ++completedExports;
        // Keep only the reference and one candidate on disk. Cap cumulative output
        // at 64 stereo float renders, even if the test stops advancing callbacks.
        while (sustained && completedExports < 64 && recorder.state() == Recorder::State::recording)
        {
            const juce::TemporaryFile candidate(output);
            if (const auto result = exportProjectMix(snapshot, candidate.getFile(), 32, control); result.failed())
                return result;
            if (!output.hasIdenticalContentTo(candidate.getFile()))
                return juce::Result::fail("Repeated export changed during capture");
            ++completedExports;
        }
        return juce::Result::ok();
    });
    RecordingWaveform::Preview preview;
    std::vector<double> timings(static_cast<std::size_t>(blocks));
    int backlog = 0, updates = 0, exportBlocks = 0;
    const auto input = [](int frame)
    {
        return static_cast<float>(0.08 * std::sin(juce::MathConstants<double>::twoPi * 110.0 * frame / rate));
    };
    const auto start = Clock::now();
    for (int index = 0; index < blocks; ++index)
    {
        std::this_thread::sleep_until(start + std::chrono::nanoseconds(1000000000LL * period * index / rate));
        block.clear();
        for (int i = 0; i < period; ++i)
            block.setSample(0, i, input(index * period + i));
        const auto before = Clock::now();
        checkedBlock(processor, block, midi);
        timings[static_cast<std::size_t>(index)] = std::chrono::duration<double, std::micro>(Clock::now() - before).count();
        backlog = std::max(backlog, recorder.queuedWriteFrames());
        if (progress.load() > 0 && bounce.wait_for(0s) != std::future_status::ready)
            ++exportBlocks;
        if (index % 12 == 0)
        {
            const auto previous = preview.frames;
            recorder.copyWaveformTo(preview);
            updates += preview.frames > previous;
        }
    }
    const auto latency = processor.getLatencySamples();
    for (int i = 0; i < latency; i += period)
    {
        block.clear();
        checkedBlock(processor, block, midi);
    }
    const auto drainMs = waitForSave(recorder, 4s);
    playback.stop();
    const auto exported = bounce.get();
    expect(exported.wasOk(), exported.getErrorMessage());
    expect(recorder.state() == Recorder::State::saved && !playback.failed(), recorder.notice());
    const auto take = recorder.latestTake();
    if (!take || take->frames != frames || updates == 0 || exportBlocks == 0)
    {
        std::cerr << "Capture incomplete. " << recorder.notice() << ". Recorded " << (take ? take->frames : 0)
                  << "/" << frames << " frames, playback " << playback.position() << ", peak sampled queue " << backlog
                  << ", preview updates " << updates << ", export overlap " << exportBlocks << " blocks" << std::endl;
        throw std::runtime_error("Missing waveform, export overlap or captured frames");
    }
    expect(!sustained || completedExports >= 2, "Sustained workload did not repeat the export");
    for (const auto& file : { take->dryFile(), take->wetFile(), output })
    {
        auto reader = AudioFilePlayer::openReader(file);
        juce::AudioBuffer<float> audio(2, frames);
        expect(reader && reader->lengthInSamples == frames && reader->read(&audio, 0, frames, 0, true, true)
               && audio.getMagnitude(0, frames) > 0.001f, "Short or silent load-test WAV");
        if (file == take->dryFile())
            for (int i = 0; i < frames; ++i)
                expect(audio.getSample(0, i) == input(i), "Backing leaked into the dry recording");
        if (file == output)
        {
            juce::AudioBuffer<float> reference(2, frames);
            expect(mix(song)->read(&reference, 0, frames, 0, true, true), "Cannot read the original backing snapshot");
            for (int channel = 0; channel < 2; ++channel)
                for (int i = 0; i < frames; ++i)
                    expect(std::abs(reference.getSample(channel, i) - audio.getSample(channel, i)) < 1.0e-6f,
                           "Concurrent export differed from the pre-recording mix");
        }
    }
    expect(placeProjectRecording(song, placement, *take).wasOk() && song.save().wasOk()
           && RecordingProject::load(song.folder.getChildFile("project.json"), song).wasOk()
           && song.tracks.back().mute, "Could not reopen the recorded pair with muted DI");
    std::ranges::sort(timings);
    std::cout << count << " tracks, ready " << readyMs << " ms, latency " << latency << " frames, DSP p99 "
              << timings[(blocks * 99 - 1) / 100] << " us, max " << timings.back() << " us, over budget "
              << std::ranges::count_if(timings, [budget](double us) { return us > budget; })
              << "/" << blocks << ", sampled queued frames " << backlog << ", preview updates " << updates
              << ", blocks with export worker active " << exportBlocks << ", completed exports " << completedExports << ", finalization " << drainMs << " ms" << '\n';
    processor.releaseResources();
}

/// Time a representative offline float mix with multiple independent tracks.
void benchmark(RecordingProject project)
{
    const auto original = project.tracks.front();
    project.trackLimit = 32;
    for (const auto count : { 4, 8, 16, 32 })
    {
        project.tracks.clear();
        for (int i = 0; i < count; ++i)
        {
            auto track = original;
            track.id = juce::Uuid().toString();
            track.clips[0].id = juce::Uuid().toString();
            track.gainDb = -24.0f;
            project.tracks.push_back(std::move(track));
        }
        auto reader = mix(project);
        juce::AudioBuffer<float> buffer(2, 512);
        const auto begin = std::chrono::steady_clock::now();
        for (int repetition = 0; repetition < 16; ++repetition)
            for (std::int64_t frame = 0; frame < reader->lengthInSamples; frame += 512)
                expect(reader->read(&buffer, 0, 512, frame, true, true), "Multitrack stress render failed");
        const auto seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
        std::cout << count << " tracks, 16 seconds of source downmixed in " << seconds << " s\n";

        ProjectPlayback playback;
        cueTracks(playback, project, 0);
        expect(playback.start(ProjectPlayback::Mode::audition), "Could not start the live mixer benchmark");
        // The 24 measured callbacks fit inside the initial read-ahead so disk scheduling does not time the mixer.
        double total = 0.0, longest = 0.0;
        for (int i = 0; i < 24; ++i)
        {
            buffer.clear();
            const auto start = std::chrono::steady_clock::now();
            const auto result = playback.mix(buffer, 0, 512, ProjectPlayback::Mode::audition);
            const auto elapsed = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count();
            expect(result == ProjectPlayback::Mix::rendered, "Live mixer benchmark ran out of buffered audio");
            total += elapsed;
            longest = std::max(longest, elapsed);
        }
        std::cout << count << " tracks, live 512-frame mix average " << total / 24.0 << " us, max " << longest << " us\n";
    }
}
} // namespace

/** Run the project suite, retain a fixture at a given path, or exercise the 30-minute capture limit.
    The opt-in long capture accepts a finalization timeout in whole seconds after --long-capture.
    --overdub-load profiles simultaneous monitored capture, playback, waveform updates and export.
    --sustained-overdub runs 16 playback lanes for one minute with repeated export comparison.
    --rig-seek accepts a NAM, a cabinet WAV and an optional phrase duration in seconds.
*/
int main(int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI juce;
    const auto longCapture = argc >= 2 && std::string_view(argv[1]) == "--long-capture";
    const auto rigSeek = argc >= 2 && std::string_view(argv[1]) == "--rig-seek";
    const auto load = argc >= 2 && std::string_view(argv[1]) == "--overdub-load";
    const auto sustained = argc >= 2 && std::string_view(argv[1]) == "--sustained-overdub";
    const auto temporary = argc < 2 || longCapture || rigSeek || load || sustained;
    const auto folder = temporary ? juce::File::getSpecialLocation(juce::File::tempDirectory)
                                        .getChildFile("cyfrin-project-" + juce::Uuid().toString())
                                  : juce::File::getCurrentWorkingDirectory().getChildFile(juce::String(argv[1]));
    try
    {
       #if defined(CYFRIN_CALLBACK_HEAP_PROBE)
        verifyHeapProbe();
       #endif
        auto finalizationTimeout = 30s;
        if (longCapture && argc > 2)
        {
            const std::string_view arg(argv[2]);
            int seconds = 0;
            const auto end = arg.data() + arg.size();
            const auto parsed = std::from_chars(arg.data(), end, seconds);
            expect(argc == 3 && parsed.ec == std::errc {} && parsed.ptr == end && seconds > 0,
                   "Usage: --long-capture [positive finalization timeout in seconds]");
            finalizationTimeout = std::chrono::seconds(seconds);
        }
        expect(!folder.exists() && folder.createDirectory().wasOk(), "Choose an unused test directory");
        if (load || sustained)
        {
            if (sustained)
                overdubLoad(folder, 16, true);
            else
                for (const int count : { 4, 8, 16 })
                    overdubLoad(folder, count);
            folder.deleteRecursively();
            return 0;
        }
        if (rigSeek)
        {
            const auto seconds = argc == 5 ? juce::String(argv[4]).getIntValue() : 20;
            expect((argc == 4 || argc == 5) && seconds >= 1 && seconds <= 300, "Usage: --rig-seek model.nam cabinet.wav [1..300]");
            const auto cwd = juce::File::getCurrentWorkingDirectory();
            liveRigSeek(folder, cwd.getChildFile(argv[2]), cwd.getChildFile(argv[3]), seconds);
            folder.deleteRecursively();
            return 0;
        }
        if (longCapture)
        {
            longRecording(folder, finalizationTimeout);
            folder.deleteRecursively();
            return 0;
        }
        recordingCapacity();
        projectDates(folder);
        const auto project = arrangement(folder);
        exportRegionAndCancellation(project);
        arrangementCrossfade(project);
        timelineSnapping(project);
        arrangementTrackRemoval(project);
        regionAudition(project);
        loopPlayback(project);
        underrun();
        longBackingPlayback(folder);
        overdub(project);
        wideInputOverdub(project);
        headphoneCue(folder);
        quickSession(folder);
        inputMonitoring(project);
        dualRigRecording(folder);
        reversibleFreeze(folder);
        liveReampAudition(folder);
        lastIdea(folder);
        alignedInputClock(folder);
        arrangementBoundary(folder);
        punchReplacement(project, 128);
        punchReplacement(project, 511);
        interruptedAlignedOverdub(folder);
        deviceLossDuringDrain(folder);
        interruptedPunch(folder);
        processedTonePlayback(folder);
        recorderMidi(project);
        projectMetronome(project);
        repeatedOverdub(folder);
        phraseAssembly(folder);
        automatedMix(project);
        performanceSession(folder);
        projectRecovery(folder);
        isolatedRecovery(folder);
       #if JUCE_LINUX
        writerFailure(folder);
       #endif
        projectInputReamp(folder);
        const auto mixerFolder = folder.getChildFile("Mixer Session");
        expect(project.folder.copyDirectoryTo(mixerFolder), "Could not create a mixer fixture");
        auto mixerProject = project;
        mixerProject.folder = mixerFolder;
        mixerProject.name = "Mixer Session";
        liveMixer(mixerProject);
        masterProtection(project);
        portableProject(project);
        benchmark(project);
        if (temporary)
            folder.deleteRecursively();
        std::cout << "Recording project tests passed\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << "\nTest directory: " << folder.getFullPathName() << '\n';
        return 1;
    }
}
