#include "features/recorder/ProjectRecording.h"
#include "features/recorder/TakeLibrary.h"
#include "infrastructure/devices/AudioFilePlayer.h"

#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace
{
using namespace cyfrin;
using namespace std::chrono_literals;
constexpr int rate = 48000, frames = 4096, start = 1003, interrupted = 74;

// Only the saving thread in the child arms the interceptor. Match the entire target
// path so the WAV writer and unrelated JUCE temporary files never trigger it.
thread_local const char* target = nullptr;
thread_local juce::String action;
thread_local bool intercepted = false;

void require(bool ok, const juce::String& reason)
{
    if (!ok)
        throw std::runtime_error(reason.toStdString());
}

/// The child has its own recorder and file worker. Fail explicitly if the writer stalls.
template <typename Predicate>
void waitFor(Predicate ready)
{
    const auto limit = std::chrono::steady_clock::now() + 4s;
    while (!ready())
    {
        require(std::chrono::steady_clock::now() < limit, "Writer timeout");
        std::this_thread::sleep_for(2ms);
    }
}

/// Use exact binary fractions, including wet peaks above unity, to detect lossy repairs.
float sample(int frame)
{
    return static_cast<float>(frame + 1) / frames;
}

/// Record a real project take from generated inputs. Exit without destructors either
/// during capture or at the exact manifest publication boundary selected by the parent.
void record(const juce::File& folder, const juce::String& scenario)
{
    RecordingProject project;
    project.name = "Last complete revision";
    project.folder = folder;
    const auto takes = folder.getChildFile("takes");
    require(!folder.exists() && takes.createDirectory().wasOk(), "Expected a fresh project");
    ProjectTrack guitar, line;
    guitar.role = ProjectTrackRole::guitar;
    guitar.name = "Guitar";
    line.role = ProjectTrackRole::inputTwo;
    line.name = "Vocal";
    project.tracks = { guitar, line };
    require(project.save().wasOk(), "Cannot save original");
    ProjectRecording placement;
    placement.projectId = project.id;
    placement.primaryTrack = guitar.id;
    placement.additionalTracks.push_back(line.id);
    placement.start = start;
    placement.sampleRate = rate;
    placement.dual = true;
    Recorder recorder;
    recorder.prepare(rate, 2, 2);
    Recorder::StartOptions options;
    options.projectInput = guitar.inputRange();
    options.additionalInputs.push_back(line.inputRange());
    options.projectJournal = placement.serialize();
    options.projectOverdub = options.alignProcessed = true;
    options.bitsPerSample = 32;
    require(recorder.start(takes, options), "Could not start recording");
    waitFor([&] { return recorder.state() == Recorder::State::recording; });
    juce::AudioBuffer<float> audio(2, frames);
    const auto append = [&]
    {
        for (int i = 0; i < frames; ++i)
        {
            audio.setSample(0, i, sample(i));
            audio.setSample(1, i, -sample(i));
        }
        require(recorder.beginBlock(audio).projectFrames == frames, "Input block rejected");
        for (int i = 0; i < frames; ++i)
        {
            audio.setSample(0, i, 2 * sample(i));
            audio.setSample(1, i, -2 * sample(i));
        }
        recorder.endBlock(audio);
        recorder.endProjectBlock(true);
    };
    append();
    if (scenario == "early" || scenario == "refresh")
    {
        RecordingWaveform::Preview preview;
        waitFor([&] { recorder.copyWaveformTo(preview); return preview.frames == frames; });
        // Test both the first header update and a later one before the next space check.
        std::this_thread::sleep_for(150ms);
        if (scenario == "refresh")
        {
            append();
            waitFor([&] { recorder.copyWaveformTo(preview); return preview.frames == 2 * frames; });
            std::this_thread::sleep_for(350ms);
        }
        require(recorder.state() == Recorder::State::recording, "Writer ended early");
        std::_Exit(interrupted);
    }
    recorder.stop();
    waitFor([&] { return recorder.state() == Recorder::State::saved; });
    const auto take = recorder.latestTake();
    require(take && placeProjectRecording(project, placement, *take).wasOk(), "Placement failed");
    project.name = "New revision";
    const auto manifest = folder.getChildFile(scenario == "backup" ? "backups/project.previous.json" : "project.json")
                                .getFullPathName();
    action = scenario;
    target = manifest.toRawUTF8();
    const auto previousDate = project.modifiedAtMs;
    const auto saved = project.save();
    target = nullptr;
    require(project.modifiedAtMs == previousDate, "A refused save advanced the modification date");
    require(intercepted && (scenario == "refuse" || scenario == "backup") && saved.failed(), "A refused rename was treated as a successful save");
    std::_Exit(interrupted);
}

/// Check every channel in the recovered copy, including the original placement offset.
void verifyAudio(const RecordingProject& project, int expectedFrames)
{
    require(project.tracks.size() == 3 && project.tracks[2].mute, "Missing linked DI");
    for (int lane = 0; lane < 3; ++lane)
    {
        const auto& clips = project.tracks[static_cast<std::size_t>(lane)].clips;
        require(clips.size() == 1 && clips.front().start == start && clips.front().offset == 0
                && clips.front().length == expectedFrames, "Incorrect placement");
        const auto reader = AudioFilePlayer::openReader(project.resolveAsset(clips.front().asset));
        const auto channels = lane == 0 ? 2 : 1;
        juce::AudioBuffer<float> audio(channels, expectedFrames);
        require(reader && reader->usesFloatingPointData && reader->lengthInSamples == expectedFrames
                && reader->numChannels == static_cast<unsigned>(channels)
                && reader->read(&audio, 0, expectedFrames, 0, true, channels == 2), "Invalid recovered stem");
        for (int ch = 0; ch < channels; ++ch)
            for (int i = 0; i < expectedFrames; ++i)
            {
                const auto gain = lane == 0 ? (ch ? -2 : 2) : lane == 1 ? -1 : 1;
                if (audio.getSample(ch, i) != sample(i % frames) * gain)
                    throw std::runtime_error("Recovered sample mismatch");
            }
    }
}

/// Only the parent reopens the interrupted project. The post-rename journal must not
/// duplicate a committed take, and a pre-rename journal must still produce a sibling copy.
void verifyCrash(const juce::File& root, const juce::String& scenario)
{
    const auto folder = root.getChildFile(scenario);
    const auto executable = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
    juce::ChildProcess child;
    require(child.start(juce::StringArray { executable.getFullPathName(), "--child", folder.getFullPathName(), scenario }),
            "Cannot start child");
    require(child.waitForProcessToFinish(7000), "Child timeout");
    const auto output = child.readAllProcessOutput();
    require(child.getExitCode() == interrupted, "Unexpected child exit. " + output);
    const auto manifest = folder.getChildFile("project.json");
    RecordingProject project;
    require(RecordingProject::load(manifest, project).wasOk(), "Live manifest became unreadable");
    if (scenario == "backup")
        require(!folder.getChildFile("backups/project.previous.json").exists(), "Refused backup was copied in place");
    else if (scenario != "early" && scenario != "refresh")
    {
        RecordingProject backup;
        require(RecordingProject::load(folder.getChildFile("backups/project.previous.json"), backup).wasOk()
                && backup.id == project.id && backup.name == "Last complete revision" && backup.end() == 0, "Invalid backup");
    }
    const auto found = findProjectRecoveries(project);
    if (scenario == "after")
    {
        require(project.name == "New revision" && found.empty(), "Committed take offered twice");
        verifyAudio(project, frames);
        return;
    }
    require(project.name == "Last complete revision" && project.end() == 0, "Lost original revision");
    require(found.size() == 1, "Interrupted take not discoverable");
    const auto before = manifest.loadFileAsString();
    juce::String warning;
    auto copy = project;
    const auto result = recoverProjectCopy(copy, found.front(), warning);
    require(result.wasOk(), result.getErrorMessage());
    require(copy.folder != folder && copy.id != project.id && manifest.loadFileAsString() == before
            && findProjectRecoveries(project).size() == 1, "Recovery changed the source");
    verifyAudio(copy, scenario == "refresh" ? 2 * frames : frames);
}
} // namespace

extern "C" int __real_rename(const char*, const char*);

/// Intercept only the final project rename in this test executable. Abrupt exits bypass
/// normal destructors. Backup and manifest refusals return a filesystem I/O error.
extern "C" int __wrap_rename(const char* from, const char* to)
{
    if (target == nullptr || std::strcmp(to, target) != 0)
        return __real_rename(from, to);
    intercepted = true;
    if (action == "before")
        std::_Exit(interrupted);
    if (action == "refuse" || action == "backup")
    {
        errno = EIO;
        return -1;
    }
    const auto result = __real_rename(from, to);
    if (action == "after" && result == 0)
        std::_Exit(interrupted);
    return result;
}

/// Run every fault in a fresh private directory. Never open an audio device or an existing project.
int main(int argc, char** argv)
{
    try
    {
        juce::ScopedJuceInitialiser_GUI init;
        if (argc == 4 && juce::String(argv[1]) == "--child")
            record(juce::File(argv[2]), argv[3]);
        require(argc == 1, "Unexpected invocation");
        char path[] = "/tmp/cyfrin-crash-XXXXXX";
        require(mkdtemp(path) != nullptr, "Cannot create disposable directory");
        const juce::File root(path);
        const auto cleanup = juce::ScopeGuard { [&] { root.deleteRecursively(); } };
        bool passed = true;
        for (const auto* scenario : { "early", "refresh", "before", "after", "refuse", "backup" })
        {
            try
            {
                verifyCrash(root, scenario);
                std::cout << scenario << " passed\n";
            }
            catch (const std::exception& error)
            {
                passed = false;
                std::cerr << scenario << " failed. " << error.what() << '\n';
            }
        }
        return passed ? 0 : 1;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
