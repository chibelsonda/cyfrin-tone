#include "apps/plugin/Processor.h"
#include "features/looper/LoopExport.h"
#include "features/looper/LooperFootswitch.h"
#include "features/looper/PerformanceLooper.h"
#include "features/midi/MidiPresetPrograms.h"
#include "features/practice/PracticeSession.h"
#include "features/recorder/Recorder.h"

#include <array>
#include <chrono>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <thread>
#include <vector>

namespace cyfrin::test
{
void digitalDelayRecall(Processor& processor);
void oversamplingRecall(Processor& processor);
void toneStackEqualizerRecall(Processor& processor);
void octaverRecall(Processor& processor);
void pitchShifterRecall(Processor& processor);
void detuneRecall(Processor& processor);
void harmonizerRecall(Processor& processor);
void expressionPitchRecall(Processor& processor, juce::AudioBuffer<float>& audio, void (*dispatchMidi)());
void polyphonicPitchRecall(Processor& processor);
void freezeRecall(Processor& processor, juce::AudioBuffer<float>& audio, void (*dispatchMidi)());
void swellRecall(Processor& processor);
void feedbackSimulatorRecall(Processor& processor);
void guitarSynthRecall(Processor& processor);
void stereoWidthRecall(Processor& processor);
void phaseInverterRecall(Processor& processor);
void branchMixerRecall(Processor& processor);
void abyRecall(Processor& processor);
void stereoBalanceRecall(Processor& processor);
}

namespace
{
using namespace cyfrin;
using Command = PerformanceLooper::Command;
using State = PerformanceLooper::State;

void require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

void testTransport()
{
    PerformanceLooper looper;
    looper.prepare(8000.0);
    require(looper.status().state == State::empty, "An empty looper did not become ready");
    constexpr int length = 101, split = 67, probe = 31;
    std::array<float, length> left {}, right {};
    for (int i = 0; i < length; ++i)
    {
        left[static_cast<std::size_t>(i)] = 0.2f + 0.002f * static_cast<float>(i);
        right[static_cast<std::size_t>(i)] = -0.35f;
    }
    require(looper.request(Command::record) && !looper.request(Command::play), "A pending record command was replaced");
    require(!looper.process(left.data(), right.data(), split)
            && !looper.process(left.data() + split, right.data() + split, length - split)
            && looper.status().state == State::recording && looper.status().length == length,
            "Loop capture changed the monitor or skipped samples");

    constexpr int monitored = length * 2 + 7, firstBlock = 37;
    std::array<float, monitored> liveLeft, liveRight;
    liveLeft.fill(0.1f);
    liveRight.fill(0.05f);
    require(looper.request(Command::play) && looper.process(liveLeft.data(), liveRight.data(), firstBlock)
            && looper.process(liveLeft.data() + firstBlock, liveRight.data() + firstBlock, monitored - firstBlock),
            "Play did not finish capture and mix the loop");
    require(looper.status().state == State::playing && looper.status().position == 7 && looper.status().length == length,
            "The loop wrapped at a callback boundary instead of its exact length");
    require(liveLeft.front() == 0.1f && liveLeft[length - 1] == 0.1f && liveLeft[length] == 0.1f,
            "The loop edges did not fade");
    require(std::abs(liveLeft[probe] - (0.1f + left[probe])) < 1.0e-6f
            && std::abs(liveRight[probe] - (0.05f + right[probe])) < 1.0e-6f
            && liveLeft[length + probe] == liveLeft[probe] && liveRight[length + probe] == liveRight[probe],
            "The loop lost stereo or changed the live guitar level");

    require(looper.request(Command::stop) && !looper.process(liveLeft.data(), liveRight.data(), firstBlock)
            && looper.status().state == State::stopped && looper.status().length == length && looper.status().position == 0,
            "Stop failed to keep and rewind the loop");
    looper.release();
    require(looper.status().state == State::unavailable, "Device release left the loop transport active");
    looper.prepare(8000.0);
    require(looper.status().state == State::stopped && looper.status().length == length,
            "Reconnecting at the same rate lost the loop");
    liveLeft.fill(0.9f);
    liveRight.fill(-0.85f);
    require(looper.request(Command::play) && looper.process(liveLeft.data(), liveRight.data(), firstBlock)
            && liveLeft[probe] == 1.0f && liveRight[probe] == -1.0f,
            "Restarting the loop did not safely mix loud signals");
    require(looper.request(Command::clear) && !looper.process(liveLeft.data(), liveRight.data(), firstBlock)
            && looper.status().state == State::empty && looper.status().length == 0, "Clear left a loop in the transport");
}

void testCapacity()
{
    PerformanceLooper looper;
    constexpr int rate = 8000, capacity = rate * PerformanceLooper::maximumSeconds, extra = 64;
    looper.prepare(rate);
    require(looper.status().capacity == capacity, "The looper did not allocate the advertised bounded duration");
    std::vector<float> mono(static_cast<std::size_t>(capacity + extra), 0.25f);
    require(looper.request(Command::record) && looper.process(mono.data(), nullptr, capacity + extra),
            "The looper did not start playback at its limit");
    require(looper.status().state == State::playing && looper.status().length == capacity && looper.status().position == extra
            && mono[capacity - 1] == 0.25f && mono[capacity] == 0.25f && mono.back() == 0.5f,
            "The loop limit did not split capture and playback at the correct sample");
    looper.release();
    looper.prepare(44100.0);
    require(looper.status().state == State::empty && looper.status().length == 0,
            "A sample-rate change left a loop playing at the wrong rate");
}

void testBarQuantization()
{
    PerformanceLooper looper;
    constexpr double rate = 8000.0, tempo = 137.0;
    constexpr double barFrames = rate * 240.0 / tempo;
    const auto fourthBar = static_cast<int>(std::lround(4.0 * barFrames));
    looper.prepare(rate);
    require(!looper.barQuantization(), "Bar quantization was enabled by default");
    looper.setBarQuantization(true);

    constexpr int captured = 42066;
    const auto request = [&](Command command)
    {
        require(looper.request(command), "A quantization test command did not reach the audio thread");
    };
    std::vector<float> left(captured, 0.2f), right(captured, -0.3f);
    request(Command::record);
    require(!looper.process(left.data(), right.data(), captured, true, tempo), "Initial capture changed the monitor");

    constexpr int waiting = 37;
    left.assign(waiting, 0.1f);
    right.assign(waiting, 0.1f);
    request(Command::play);
    require(!looper.process(left.data(), right.data(), waiting, true, 80.0), "Quantized playback started before the bar end");
    auto status = looper.status();
    require(status.state == State::recording && status.length == captured + waiting && status.queuedEnd == fourthBar,
            "Finishing the loop lost the captured tempo or rounded each bar separately");

    const auto remaining = fourthBar - status.length;
    constexpr int tail = 48;
    left.assign(static_cast<std::size_t>(remaining + tail), 0.1f);
    right.assign(left.size(), 0.1f);
    require(looper.process(left.data(), right.data(), remaining + tail, true, 80.0),
            "Quantized playback did not begin inside the block at the bar end");
    status = looper.status();
    require(status.state == State::playing && status.length == fourthBar && status.position == tail && status.queuedEnd == 0
            && left[static_cast<std::size_t>(remaining - 1)] == 0.1f
            && std::abs(left.back() - 0.3f) < 1.0e-6f && std::abs(right.back() + 0.2f) < 1.0e-6f,
            "The playback handoff changed a recorded sample or missed the stereo loop onset");

    request(Command::clear);
    looper.process(left.data(), right.data(), 1);
    constexpr int oneBar = 16000;
    left.assign(oneBar, 0.2f);
    request(Command::record);
    looper.process(left.data(), nullptr, oneBar);
    request(Command::play);
    require(looper.process(left.data(), nullptr, 1) && looper.status().length == oneBar,
            "Play at an exact boundary added another bar");

    request(Command::clear);
    looper.process(left.data(), nullptr, 1);
    request(Command::record);
    looper.process(left.data(), nullptr, 1024);
    request(Command::play);
    looper.process(left.data(), nullptr, 1);
    request(Command::stop);
    looper.process(left.data(), nullptr, 1);
    require(looper.status().state == State::stopped && looper.status().length == 1025 && looper.status().queuedEnd == 0,
            "Stop did not cancel a pending bar end immediately");

    request(Command::clear);
    looper.process(left.data(), nullptr, 1);
    constexpr int limit = 24 * static_cast<int>(rate);
    left.assign(limit + tail, 0.25f);
    request(Command::record);
    require(looper.process(left.data(), nullptr, limit + tail, true, 30.0), "The quantized capture limit did not start playback");
    require(looper.status().state == State::playing && looper.status().recordingLimit == limit
            && looper.status().length == limit && looper.status().position == tail,
            "A slow tempo kept an incomplete bar at the recording limit");
}

void testTempoSync()
{
    PerformanceLooper looper;
    constexpr int oneBar = 16000;
    constexpr double rate = 8000.0;
    looper.prepare(rate);
    require(!looper.tempoSync(), "Tempo sync was on by default");
    looper.setBarQuantization(true);
    looper.setTempoSync(true);

    std::vector<float> recordedLeft(oneBar), recordedRight(oneBar);
    for (std::size_t i = 0; i < recordedLeft.size(); ++i)
    {
        recordedLeft[i] = 0.1f + 0.00001f * static_cast<float>(i);
        recordedRight[i] = -0.18f + 0.000005f * static_cast<float>(i);
    }
    const auto send = [&](Command command)
    {
        require(looper.request(command), "A tempo sync test command did not reach the audio thread");
    };
    const auto render = [&](int frames, double bpm, float input = 0.0f)
    {
        const auto size = static_cast<std::size_t>(frames);
        std::array buffer { std::vector<float>(size, input), std::vector<float>(size, input) };
        looper.process(buffer[0].data(), buffer[1].data(), frames, true, bpm);
        return buffer;
    };

    send(Command::record);
    looper.process(recordedLeft.data(), recordedRight.data(), oneBar);
    send(Command::play);
    render(101, 120.0);
    require(looper.status().capturedBars == 1 && looper.status().playbackSpeed == 1.0 && looper.status().position == 101,
            "Tempo sync altered playback at the captured tempo");

    const auto slowed = render(20, 60.0, 0.05f);
    require(looper.status().playbackSpeed == 0.5 && looper.status().position == 111,
            "Slowing playback displaced the playhead or used the wrong rate");
    require(std::abs(slowed[0][1] - (0.05f + std::lerp(recordedLeft[101], recordedLeft[102], 0.5f))) < 1.0e-6f
            && std::abs(slowed[1][1] - (0.05f + std::lerp(recordedRight[101], recordedRight[102], 0.5f))) < 1.0e-6f,
            "Tempo sync did not interpolate both channels independently of the live input");

    const auto faster = render(17, 240.0);
    require(looper.status().playbackSpeed == 2.0 && looper.status().position == 145 && faster[0][1] == recordedLeft[113],
            "Increasing the tempo did not continue playback from the current frame");
    send(Command::overdub);
    render(1, 240.0);
    require(looper.status().state == State::playing && !looper.status().canUndo,
            "Overdub started while playback was off the original sample grid");

    send(Command::stop);
    render(1, 137.0);
    send(Command::play);
    constexpr double targetFrames = rate * 240.0 / 137.0;
    const auto elapsed = static_cast<int>(std::lround(8.0 * targetFrames)) + 13;
    render(elapsed, 137.0);
    const auto expectedPosition = static_cast<int>((elapsed - 8.0 * targetFrames) * oneBar / targetFrames);
    require(looper.status().position == expectedPosition && looper.status().length == oneBar,
            "Tempo sync rounded each playback cycle or modified the recording length");

    send(Command::overdub);
    render(1, 120.0);
    render(20, 240.0);
    require(looper.status().state == State::overdubbing && looper.status().playbackSpeed == 1.0,
            "A tempo change resampled a pass while it was being overdubbed");
    send(Command::overdub);
    render(1, 240.0);
    require(looper.status().state == State::playing && looper.status().playbackSpeed == 2.0,
            "Playback did not follow the new tempo after the overdub finished");
    looper.setTempoSync(false);
    render(1, 240.0);
    require(looper.status().playbackSpeed == 1.0, "Disabling tempo sync did not restore the recorded speed");

    send(Command::clear);
    render(1, 120.0);
    looper.setTempoSync(true);
    send(Command::record);
    render(1000, 120.0);
    send(Command::stop);
    render(1, 120.0);
    send(Command::play);
    render(10, 240.0);
    require(looper.status().capturedBars == 0 && looper.status().playbackSpeed == 1.0 && looper.status().position == 10,
            "Tempo sync changed a recording that ended off the bar grid");
}

void testOverdubHistory()
{
    PerformanceLooper looper;
    looper.prepare(8000.0);
    constexpr int length = 1100;
    const auto request = [&](Command command)
    {
        require(looper.request(command), "An overdub test command did not reach the audio thread");
    };
    const auto render = [&](int frames, float left = 0.0f, float right = 0.0f, bool monitor = true)
    {
        const auto size = static_cast<std::size_t>(frames);
        std::array audio { std::vector<float>(size, left), std::vector<float>(size, right) };
        looper.process(audio[0].data(), audio[1].data(), frames, monitor);
        return audio;
    };
    const auto matches = [](const auto& audio, std::size_t index, float left, float right)
    {
        return std::abs(audio[0][index] - left) < 1.0e-6f && std::abs(audio[1][index] - right) < 1.0e-6f;
    };
    const auto replay = [&]
    {
        request(Command::stop);
        render(1);
        request(Command::play);
        return render(length);
    };

    request(Command::record);
    render(length, 0.2f, -0.3f);
    request(Command::play);
    render(460);
    const auto baseStatus = looper.status();
    require(!baseStatus.canUndo && !baseStatus.canRedo, "The initial recording appeared in overdub history");
    request(Command::overdub);
    const auto firstPass = render(100, 0.12f, -0.07f);
    require(looper.status().state == State::overdubbing && looper.status().canUndo && looper.status().position == 560
            && matches(firstPass, 52, 0.32f, -0.37f), "Overdub changed phase or counted the live signal twice");
    request(Command::overdub);
    render(1);
    require(looper.status().state == State::playing && looper.status().position == 561,
            "Finishing an overdub interrupted playback");

    const auto withFirstPass = replay();
    require(matches(withFirstPass, 459, 0.2f, -0.3f) && matches(withFirstPass, 560, 0.2f, -0.3f)
            && matches(withFirstPass, 460, 0.32f, -0.37f) && matches(withFirstPass, 511, 0.32f, -0.37f)
            && matches(withFirstPass, 512, 0.32f, -0.37f) && matches(withFirstPass, 559, 0.32f, -0.37f),
            "A partial overdub changed or lost samples across a storage page boundary");
    render(505);
    request(Command::overdub);
    const auto secondPass = render(length + 30, 0.05f, -0.03f);
    require(looper.status().position == 535 && matches(secondPass, length + 1, 0.42f, -0.43f),
            "An overdub failed to accumulate when it wrapped the loop");

    request(Command::undo);
    const auto afterUndo = render(20);
    const auto status = looper.status();
    require(status.state == State::playing && status.position == 555 && status.length == length
            && !status.canUndo && status.canRedo,
            "Undo during an overdub stopped or displaced loop playback");
    require(afterUndo[0].front() > 0.32f && afterUndo[0].front() < 0.37f && matches(afterUndo, 15, 0.32f, -0.37f),
            "Undo did not fade back to the previous overdub");

    request(Command::redo);
    const auto afterRedo = render(20);
    const auto restored = looper.status();
    require(restored.state == State::playing && restored.position == 575 && restored.length == length
            && restored.canUndo && !restored.canRedo, "Redo displaced playback or failed to restore Undo");
    require(afterRedo[0].front() > 0.32f && afterRedo[0].front() < 0.37f && matches(afterRedo, 15, 0.25f, -0.33f),
            "Redo did not fade into the restored overdub");
    const auto withSecondPass = replay();
    require(matches(withSecondPass, 100, 0.25f, -0.33f) && matches(withSecondPass, 505, 0.42f, -0.43f)
            && matches(withSecondPass, 535, 0.37f, -0.4f), "Redo lost part of the overdub across the loop wrap");
    request(Command::undo);
    render(1);
    require(replay() == withFirstPass, "Undo discarded a previous layer or retained part of the latest pass");

    request(Command::overdub);
    render(150, -0.04f, 0.1f);
    require(!looper.status().canRedo, "A new overdub kept the discarded pass available for Redo");
    request(Command::stop);
    render(1);
    looper.release();
    looper.prepare(8000.0);
    require(looper.status().state == State::stopped && looper.status().canUndo,
            "A same-rate device reconnect lost undo for a stopped overdub");
    const auto withNewPass = replay();
    require(matches(withNewPass, 50, 0.16f, -0.2f), "Stopping while overdubbing discarded the new layer");
    request(Command::stop);
    render(1);
    request(Command::undo);
    render(1);
    require(looper.status().state == State::stopped && !looper.status().canUndo && replay() == withFirstPass,
            "Undo on a stopped loop restarted playback or restored the wrong pass");
    looper.release();
    looper.prepare(8000.0);
    require(looper.status().canRedo, "A same-rate device reconnect lost the undone overdub");
    request(Command::redo);
    const auto audition = render(8, 0.1f, 0.2f, false);
    require(looper.status().state == State::stopped && looper.status().position == 0 && looper.status().canUndo
            && matches(audition, 4, 0.1f, 0.2f), "Redo interrupted a saved-take audition or restarted the loop");
    require(replay() == withNewPass, "Redo did not restore the stopped overdub exactly");

    request(Command::undo);
    render(1);
    request(Command::clear);
    render(1);
    require(looper.status().state == State::empty && !looper.status().canRedo,
            "Clear left an overdub available for Redo");
}

void testPlaybackLevel()
{
    PerformanceLooper looper;
    looper.prepare(8000.0);
    constexpr int length = 1500;
    const auto request = [&](Command command)
    {
        require(looper.request(command), "A playback level test command did not reach the audio thread");
    };
    const auto render = [&](int frames, float left, float right)
    {
        const auto size = static_cast<std::size_t>(frames);
        std::array audio { std::vector<float>(size, left), std::vector<float>(size, right) };
        looper.process(audio[0].data(), audio[1].data(), frames);
        return audio;
    };
    const auto matches = [](const auto& audio, std::size_t index, float left, float right)
    {
        return std::abs(audio[0][index] - left) < 1.0e-6f && std::abs(audio[1][index] - right) < 1.0e-6f;
    };

    require(looper.level() == 0.0f, "Loop playback level did not default to unity");
    looper.setLevel(-20.0f);
    looper.setLevel(std::numeric_limits<float>::quiet_NaN());
    require(looper.level() == -20.0f, "A non-finite loop level replaced a valid setting");
    request(Command::record);
    render(length, 0.4f, -0.2f);
    request(Command::play);
    require(matches(render(300, 0.1f, 0.05f), 100, 0.14f, 0.03f),
            "Loop level did not attenuate the loop independently of the live stereo input");

    looper.setLevel(-100.0f);
    require(looper.level() == PerformanceLooper::minimumLevel, "Loop level was not clamped to its mute endpoint");
    const auto fading = render(800, 0.1f, 0.05f);
    require(fading[0].front() > 0.13f && fading[0].front() < 0.14f && matches(fading, 799, 0.1f, 0.05f),
            "Muting the loop did not ramp smoothly to silence");
    require(matches(render(16, 0.1f, 0.05f), 0, 0.1f, 0.05f) && looper.status().position == 1116,
            "A muted loop changed the live signal or stopped advancing");

    request(Command::overdub);
    const auto monitored = render(100, 0.12f, -0.05f);
    require(matches(monitored, 50, 0.12f, -0.05f), "The loop became audible while overdubbing at the mute setting");
    request(Command::stop);
    render(1, 0.0f, 0.0f);
    looper.setLevel(12.0f);
    require(looper.level() == PerformanceLooper::maximumLevel, "Loop level was not clamped to unity");
    request(Command::play);
    const auto restored = render(length, 0.0f, 0.0f);
    require(matches(restored, 1115, 0.4f, -0.2f) && matches(restored, 1200, 0.52f, -0.25f),
            "Changing the loop level attenuated the stored capture or muted an overdub");
}

void testLoopExport(const juce::File& folder)
{
    PerformanceLooper looper;
    constexpr int rate = 8000, length = 1100;
    looper.prepare(rate);
    const auto send = [&](Command command, int count, float left = 0.0f, float right = 0.0f)
    {
        require(looper.request(command), "A loop export test command did not reach the audio thread");
        std::vector<float> l(static_cast<std::size_t>(count), left), r(static_cast<std::size_t>(count), right);
        looper.process(l.data(), r.data(), count);
    };

    require(looper.copyRecording().frames.empty(), "An empty looper produced audio for export");
    send(Command::record, length, 0.4f, -0.3f);
    require(looper.copyRecording().frames.empty(), "Export read the loop during initial capture");
    send(Command::play, 500);
    send(Command::overdub, 180, 0.1f, -0.2f);
    require(looper.copyRecording().frames.empty(), "Export read a partially written overdub");
    send(Command::overdub, 1);
    looper.setLevel(PerformanceLooper::minimumLevel);
    const auto playing = looper.status();
    const auto snapshot = looper.copyRecording();
    require(snapshot.sampleRate == rate && snapshot.frames.size() == length && looper.status().position == playing.position,
            "Export changed loop playback position or copied the wrong format");
    send(Command::undo, 1);
    require(looper.copyRecording().frames.at(550)[0] == 0.4f, "Export did not reflect Undo");
    send(Command::redo, 1);
    require(looper.copyRecording().frames == snapshot.frames, "Export did not restore the overdub after Redo");
    send(Command::clear, 1);

    const auto output = folder.getChildFile("Exported Loop.wav");
    require(output.replaceWithText("previous file"), "Could not create the export replacement fixture");
    require(exportLoop(snapshot, output).wasOk(), "Could not write the loop WAV");
    require(exportLoop(looper.copyRecording(), output).failed(), "An empty export replaced an existing WAV");
    const auto reader = AudioFilePlayer::openReader(output);
    require(reader && reader->sampleRate == rate && reader->numChannels == 2
            && reader->bitsPerSample == 24 && reader->lengthInSamples == length,
            "The loop WAV had the wrong rate, channel count, word size, or duration");
    juce::AudioBuffer<float> audio(2, length);
    require(reader->read(&audio, 0, length, 0, true, true), "Could not read samples from the exported loop");
    require(audio.getSample(0, 0) == 0.0f && audio.getSample(1, length - 1) == 0.0f
            && std::abs(audio.getSample(0, 499) - 0.4f) < 4.0e-7f
            && std::abs(audio.getSample(0, 550) - 0.5f) < 4.0e-7f
            && std::abs(audio.getSample(1, 550) + 0.5f) < 4.0e-7f,
            "Export lost the stereo overdub, used the muted monitor level, or omitted the seam fades");
}

void testMidiFootswitches(Processor& processor, juce::AudioBuffer<float>& audio)
{
    auto& looper = *processor.standaloneLooper();
    auto& footswitch = *processor.standaloneMidiSwitches();
    const auto frames = audio.getNumSamples();
    constexpr float guitar = 0.2f;
    juce::MidiBuffer midi;
    const auto send = [&](int controller, int value, int position)
    {
        midi.addEvent(juce::MidiMessage::controllerEvent(3, controller, value), position);
    };
    const auto render = [&]
    {
        audio.clear();
        juce::FloatVectorOperations::fill(audio.getWritePointer(0), guitar, frames);
        processor.processBlockBypassed(audio, midi);
        require(midi.isEmpty(), "The standalone processor left MIDI events in its output");
    };

    const auto clear = [&]
    {
        require(looper.request(Command::clear), "Could not clear the loop before checking MIDI footswitches");
        render();
    };
    clear();
    looper.setBarQuantization(false);
    looper.setLevel(0.0f);
    send(80, 127, 48);
    render();
    require(looper.status().state == State::empty, "The disabled MIDI footswitch started recording");

    footswitch.setLooperEnabled(true);
    send(80, 127, 48);
    send(80, 0, 80);
    send(84, 127, 120);
    render();
    require(looper.status().state == State::recording && looper.status().length == frames - 48,
            "Record ignored the MIDI event position, or release and unrelated events triggered the loop");

    send(80, 127, 64);
    send(81, 127, 400);
    render();
    const auto base = looper.copyRecording();
    require(looper.status().state == State::stopped && base.frames.size() == static_cast<std::size_t>(frames + 16)
            && std::abs(audio.getSample(0, 200) - 2.0f * guitar) < 1.0e-6f
            && std::abs(audio.getSample(0, 400) - guitar) < 1.0e-6f,
            "Play and Stop did not both apply at their MIDI event positions");

    send(80, 127, 73);
    send(80, 127, 250);
    render();
    require(looper.status().state == State::overdubbing, "The MIDI footswitch did not start an overdub");
    send(80, 127, 100);
    render();
    const auto layered = looper.copyRecording();
    require(looper.status().state == State::playing && looper.status().canUndo && layered.frames != base.frames,
            "The MIDI footswitch did not commit the overdub");
    send(81, 127, 0);
    send(82, 127, 30);
    send(82, 0, 60);
    render();
    require(looper.status().state == State::stopped && looper.status().canRedo && looper.copyRecording().frames == base.frames,
            "The MIDI Undo button did not restore the original loop while stopped");
    send(83, 127, 0);
    render();
    require(looper.copyRecording().frames == layered.frames, "The MIDI Redo button did not restore the overdub");

    clear();
    looper.setBarQuantization(true);
    send(80, 127, 0);
    render();
    send(80, 127, 32);
    send(80, 0, 64);
    send(80, 127, 96);
    render();
    require(looper.status().queuedEnd == 123871 && looper.status().state == State::recording,
            "The MIDI footswitch did not respect a queued bar end at the standalone tempo");
}

void runMidiTimer()
{
    std::this_thread::sleep_for(std::chrono::milliseconds(12));
    juce::Timer::callPendingTimersSynchronously();
}

void testMidiLearn(Processor& processor, juce::AudioBuffer<float>& audio)
{
    auto& looper = *processor.standaloneLooper();
    auto& footswitch = *processor.standaloneMidiSwitches();
    using Kind = MidiSwitches::Kind;
    using Target = MidiSwitches::Target;
    const auto frames = audio.getNumSamples();
    juce::MidiBuffer midi;
    const auto send = [&](int channel, int cc, int value, int position = 0)
    {
        midi.addEvent(juce::MidiMessage::controllerEvent(channel, cc, value), position);
    };
    const auto render = [&]
    {
        audio.clear();
        juce::FloatVectorOperations::fill(audio.getWritePointer(0), 0.2f, frames);
        processor.processBlockBypassed(audio, midi);
        runMidiTimer();
    };

    require(looper.request(Command::clear), "Could not clear the loop before checking MIDI Learn");
    render();
    looper.setBarQuantization(false);
    footswitch.setLooperEnabled(false);
    footswitch.learn(Target::loopAdvance);
    send(5, 74, 0);
    send(5, 102, 127, 8);
    render();
    require(footswitch.learning() == Target::loopAdvance, "MIDI Learn captured a release or the global bypass control");
    send(5, 102, 0);
    send(5, 74, 127, 32);
    render();
    require(footswitch.learning() == Target::none && footswitch.binding(Target::loopAdvance).kind == Kind::controller
            && footswitch.binding(Target::loopAdvance).number == 74 && footswitch.binding(Target::loopAdvance).channel == 5,
            "MIDI Learn did not assign the pressed CC and channel");
    require(looper.status().state == State::empty, "The learning press started the loop");

    footswitch.setLooperEnabled(true);
    send(5, 80, 127);
    send(3, 74, 127, 16);
    render();
    require(looper.status().state == State::empty, "The old mapping or a different channel still fired after learning");
    send(5, 74, 127, 64);
    render();
    require(looper.status().state == State::recording && looper.status().length == frames - 64,
            "The learned switch did not start recording at the MIDI event position");

    footswitch.learn(Target::loopStop);
    send(5, 74, 127);
    render();
    require(footswitch.binding(Target::loopAdvance).kind == Kind::none && footswitch.binding(Target::loopStop).number == 74
            && looper.status().state == State::recording, "Reassignment duplicated a binding or triggered Stop while learning");
    send(5, 74, 127, 128);
    render();
    require(looper.status().state == State::stopped && looper.status().length == 2 * frames + 64,
            "The reassigned switch did not stop at its MIDI event position");

    footswitch.learn(Target::loopAdvance);
    midi.addEvent(juce::MidiMessage::noteOff(7, 42), 0);
    midi.addEvent(juce::MidiMessage::noteOn(7, 42, static_cast<juce::uint8>(0)), 8);
    render();
    require(footswitch.learning() == Target::loopAdvance, "MIDI Learn captured a note release");
    midi.addEvent(juce::MidiMessage::noteOn(7, 42, static_cast<juce::uint8>(90)), 0);
    render();
    require(footswitch.binding(Target::loopAdvance).kind == Kind::note && footswitch.binding(Target::loopAdvance).number == 42
            && footswitch.binding(Target::loopAdvance).channel == 7 && looper.status().state == State::stopped,
            "MIDI Learn did not capture the note press independently of transport");
    midi.addEvent(juce::MidiMessage::noteOn(7, 42, static_cast<juce::uint8>(90)), 56);
    render();
    require(looper.status().state == State::playing && looper.status().position == frames - 56,
            "The learned MIDI note did not resume playback at its event position");

    footswitch.learn(Target::loopUndo);
    footswitch.learn(Target::none);
    send(7, 32, 127);
    render();
    require(footswitch.learning() == Target::none && footswitch.binding(Target::loopUndo).number == 82,
            "Cancel MIDI Learn did not keep the previous mapping");
    MidiSwitches restored;
    const auto assignments = footswitch.saveAssignments();
    require(restored.restoreAssignments(*assignments) && restored.saveAssignments()->isEquivalentTo(assignments.get(), true)
            && !restored.looperEnabled(),
            "Restoring assignments lost the mapping or enabled the switches automatically");
    require(!restored.restoreAssignments(juce::XmlElement("Invalid"))
            && restored.saveAssignments()->isEquivalentTo(assignments.get(), true),
            "Malformed settings replaced a valid footswitch mapping");
    footswitch.resetLooper();
    require(footswitch.binding(Target::loopAdvance).number == 80 && footswitch.binding(Target::loopStop).channel == 0,
            "Reset did not restore the default CC assignments");
}

void testRigMidiLearn(Processor& processor, juce::AudioBuffer<float>& audio)
{
    auto& switches = *processor.standaloneMidiSwitches();
    auto& looper = *processor.standaloneLooper();
    using Target = MidiSwitches::Target;
    using Kind = MidiSwitches::Kind;
    const auto bypass = [&] { return processor.getBypassParameter()->getValue() >= 0.5f; };
    const auto drive = MidiSwitches::rackTarget(Slot::drive);
    const auto secondDrive = MidiSwitches::rackTarget(Slot::drive2);
    require(processor.duplicateEffect(Slot::drive) && processor.effectEnabled(Slot::drive)
            && processor.effectEnabled(Slot::drive2), "Could not prepare independent drive slots for MIDI Learn");

    const auto render = [&](int controller, int value = 127, int channel = 6, int repeats = 1)
    {
        juce::MidiBuffer midi;
        for (int i = 0; i < repeats; ++i)
            midi.addEvent(juce::MidiMessage::controllerEvent(channel, controller, value), 24 + i);
        audio.clear();
        processor.processBlock(audio, midi);
        runMidiTimer();
    };

    switches.learn(Target::rigBypass);
    render(75, 0);
    require(switches.learning() == Target::rigBypass, "Rig bypass learned a release event");
    render(75);
    require(!bypass() && switches.binding(Target::rigBypass).number == 75,
            "The learning press toggled bypass or failed to assign its CC");
    render(75, 127, 7);
    require(!bypass(), "Rig bypass accepted the wrong MIDI channel");
    render(75);
    require(bypass(), "The learned footswitch did not toggle the rig bypass parameter");
    render(75, 0);
    require(bypass(), "Releasing the learned switch changed rig bypass");
    render(75, 127, 6, 2);
    require(bypass(), "Two queued presses did not cancel each other");
    render(75);
    require(!bypass(), "The learned footswitch did not re-enable the rig");

    switches.learn(secondDrive);
    render(76);
    render(76);
    require(processor.effectEnabled(Slot::drive) && !processor.effectEnabled(Slot::drive2),
            "MIDI bypass toggled the wrong drive instance");
    const auto loopState = looper.status().state;
    switches.learn(drive);
    render(80);
    require(switches.binding(Target::loopAdvance).kind == Kind::none && switches.binding(drive).number == 80,
            "Learning an effect switch did not transfer the overlapping Looper assignment");
    render(80);
    require(!processor.effectEnabled(Slot::drive) && !processor.effectEnabled(Slot::drive2)
            && looper.status().state == loopState, "A reassigned footswitch still drove the Looper");

    processor.removeEffect(Slot::drive2);
    render(76);
    require(!processor.effectEnabled(Slot::drive2), "A MIDI press changed a removed slot's switch parameter");
    switches.clear(drive);
    render(80);
    require(!processor.effectEnabled(Slot::drive), "Clearing an effect assignment left it active");

    MidiSwitches restored;
    const auto assignments = switches.saveAssignments();
    require(restored.restoreAssignments(*assignments) && restored.binding(secondDrive).number == 76
            && restored.binding(Target::rigBypass).channel == 6 && restored.binding(drive).kind == Kind::none,
            "Saved rig assignments lost the target, channel, or removed mapping");
}

void testProgramChange(Processor& processor, juce::AudioBuffer<float>& audio)
{
    const auto catalog = studioPresets();
    auto& looper = *processor.standaloneLooper();
    const auto currentLoop = looper.status();
    const auto tempoSync = looper.tempoSync();
    require(processor.selectFactoryPreset(0) && processor.presetName() == catalog[0].name,
            "Could not load the first factory preset through the shared recall path");
    require(processor.duplicateEffect(Slot::drive), "Could not prepare an edited rack for Program Change");

    juce::MidiBuffer midi;
    const auto render = [&]
    {
        audio.clear();
        processor.processBlock(audio, midi);
        require(midi.isEmpty(), "Program Change was left in the MIDI output");
    };

    midi.addEvent(juce::MidiMessage::programChange(2, 1), 15);
    render();
    require(processor.presetName() == catalog[0].name && processor.routingState().chain.contains(Slot::drive2),
            "Program Change recalled a preset on the audio callback");
    runMidiTimer();
    require(processor.presetName() == catalog[1].name && processor.activePresetProgram() == 1 && !processor.effectEnabled(Slot::drive)
            && !processor.routingState().chain.contains(Slot::drive2),
            "Program Change did not use the same preset and rack as factory recall");

    processor.setEffectEnabled(Slot::drive, true);
    midi.addEvent(juce::MidiMessage::programChange(16, 1), 3);
    render();
    runMidiTimer();
    require(!processor.effectEnabled(Slot::drive), "Program Change did not recall the currently selected preset again");

    constexpr int cabinetPreset = 17;
    midi.addEvent(juce::MidiMessage::controllerEvent(3, 0, 3), 0);
    midi.addEvent(juce::MidiMessage::programChange(3, 2), 25);
    midi.addEvent(juce::MidiMessage::programChange(3, cabinetPreset), 25);
    midi.addEvent(juce::MidiMessage::programChange(3, 127), 60);
    render();
    runMidiTimer();
    const auto& selected = catalog[cabinetPreset];
    require(processor.presetName() == selected.name && processor.ampModel(Slot::amp) == AmpModel::trestle
            && processor.assetStatus(Slot::cabinet).cabinet == selected.cabinet,
            "Program Change did not keep the latest valid request or recall its factory amplifier and cabinet");
    midi.addEvent(juce::MidiMessage::programChange(1, 127), 0);
    render();
    runMidiTimer();
    require(processor.presetName() == selected.name, "An unassigned program changed the loaded preset");
    const auto after = looper.status();
    require(after.length == currentLoop.length && after.state == currentLoop.state && looper.tempoSync() == tempoSync,
            "A preset change cleared or stopped the loop");
}

void testUserPresetProgramChange(Processor& processor, juce::AudioBuffer<float>& audio, const juce::File& folder)
{
    auto& assignments = *processor.standaloneMidiPresets();
    constexpr auto program = MidiPresetPrograms::firstUserProgram;
    const auto file = folder.getChildFile("Rock & Blues.cyfrin");
    require(processor.selectFactoryPreset(10) && processor.insertEffect(Slot::noiseSuppressor)
            && processor.duplicateEffect(Slot::noiseSuppressor), "Could not build the user MIDI preset fixture");
    processor.setPresetName("Rock & Blues");
    processor.setEffectEnabled(Slot::noiseSuppressor, false);
    juce::MemoryBlock state;
    processor.getStateInformation(state);
    require(file.replaceWithData(state.getData(), state.getSize()), "Could not save the user MIDI preset fixture");
    require(processor.selectFactoryPreset(0), "Could not restore the factory rig before assignment");
    const auto previousName = processor.presetName();

    require(!processor.assignMidiPreset(program - 1, file) && !processor.assignMidiPreset(128, file)
            && processor.assignMidiPreset(program, file), "MIDI preset assignment did not enforce its program range");
    require(processor.presetName() == previousName && !processor.routingState().chain.contains(Slot::noiseSuppressor2),
            "Assigning a user preset changed the active rig");

    const auto malformed = folder.getChildFile("Invalid.cyfrin");
    const juce::MemoryBlock oversized(65537, true);
    require(malformed.replaceWithData(oversized.getData(), oversized.getSize()), "Could not create oversized preset");
    require(!processor.assignMidiPreset(program, malformed), "MIDI accepted an oversized preset");
    require(malformed.replaceWithText("not a valid preset"), "Could not create invalid preset");
    require(!processor.assignMidiPreset(program, malformed) && assignments.file(program) == file,
            "An invalid preset replaced an existing MIDI assignment");

    const auto saved = assignments.saveAssignments()->toString();
    const auto xml = juce::parseXML(saved);
    processor.clearMidiPreset(program);
    require(xml && !assignments.isAssigned(program) && assignments.restoreAssignments(*xml)
            && assignments.file(program) == file, "MIDI preset assignments did not round-trip through settings");
    xml->addChildElement(new juce::XmlElement(*xml->getFirstChildElement()));
    require(!assignments.restoreAssignments(*xml) && assignments.isAssigned(program),
            "Malformed settings partially changed the assignment table");

    const auto send = [&](bool appendUnassigned = false)
    {
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::programChange(16, program), 0);
        if (appendUnassigned)
            midi.addEvent(juce::MidiMessage::programChange(16, 127), 25);
        audio.clear();
        processor.processBlock(audio, midi);
    };
    send(true);
    require(processor.presetName() == previousName, "MIDI applied a user preset on the audio thread");
    runMidiTimer();
    require(processor.presetName() == "Rock & Blues" && processor.activePresetProgram() == program
            && processor.ampModel(Slot::amp) == AmpModel::loxley
            && processor.routingState().chain.contains(Slot::noiseSuppressor2)
            && !processor.effectEnabled(Slot::noiseSuppressor) && processor.effectEnabled(Slot::noiseSuppressor2),
            "MIDI did not restore the assigned user preset and its second-word rack slots");

    const auto moved = folder.getChildFile("Moved.cyfrin");
    require(file.moveFileTo(moved) && processor.selectFactoryPreset(0), "Could not move the assigned preset file");
    send();
    runMidiTimer();
    require(processor.presetName() == previousName && processor.midiPresetError().contains("Rock & Blues.cyfrin")
            && assignments.isAssigned(program), "A missing preset changed the rig or lost its assignment");
    require(moved.moveFileTo(file), "Could not restore the assigned preset file");
    send();
    runMidiTimer();
    require(processor.presetName() == "Rock & Blues" && processor.midiPresetError().isEmpty(),
            "MIDI did not recover after the assigned preset file was restored");

    processor.clearMidiPreset(program);
    require(processor.selectFactoryPreset(0), "Could not reset the rig before checking removal");
    send();
    runMidiTimer();
    require(processor.presetName() == previousName && assignments.saveAssignments()->getNumChildElements() == 0,
            "A cleared MIDI program still recalled its preset or persisted in settings");
}

void testWahExpression(Processor& processor, juce::AudioBuffer<float>& audio)
{
    auto& switches = *processor.standaloneMidiSwitches();
    using Target = MidiSwitches::Target;
    using Kind = MidiSwitches::Kind;
    constexpr auto primary = MidiSwitches::expressionTarget(Slot::wah);
    constexpr auto secondary = MidiSwitches::expressionTarget(Slot::wah2);
    require(processor.selectFactoryPreset(0) && processor.insertEffect(Slot::wah, Slot::amp, SignalRouting::Placement::before)
            && processor.duplicateEffect(Slot::wah), "Could not prepare two wahs for the MIDI expression test");
    processor.setEffectEnabled(Slot::wah, false);
    processor.setEffectEnabled(Slot::wah2, false);
    const auto position = [&](Slot slot)
    {
        return processor.automation().getRawParameterValue(Processor::parameterId(slot, Param::wahPosition))->load();
    };
    const auto original = position(Slot::wah);
    const auto event = [&](const juce::MidiMessage& message, bool dispatch = true)
    {
        juce::MidiBuffer midi;
        midi.addEvent(message, 12);
        audio.clear();
        processor.processBlock(audio, midi);
        if (dispatch)
            runMidiTimer();
    };
    const auto control = [&](int channel, int cc, int value, bool dispatch = true)
    {
        event(juce::MidiMessage::controllerEvent(channel, cc, value), dispatch);
    };

    switches.learn(primary);
    event(juce::MidiMessage::noteOn(4, 60, static_cast<juce::uint8>(100)));
    control(4, 32, 90);
    control(4, 120, 90);
    require(switches.learning() == primary, "Wah expression learned a note or a non-expression CC");
    control(4, 11, 12);
    const auto learned = switches.binding(primary);
    require(learned.kind == Kind::controller && learned.number == 11 && learned.channel == 4
            && switches.learning() == Target::none && position(Slot::wah) == original,
            "Wah expression did not learn a low CC value without applying the learning movement");
    control(3, 11, 127);
    require(position(Slot::wah) == original, "Wah expression responded on the wrong channel");
    control(4, 11, 0, false);
    control(4, 11, 45, false);
    require(position(Slot::wah) == original, "Expression updated the parameter from the audio callback");
    runMidiTimer();
    require(std::abs(position(Slot::wah) - 100.0f * 45.0f / 127.0f) < 0.1f && position(Slot::wah2) == original,
            "The existing wah parameter did not receive the most recent MIDI position or changed both slots");

    switches.learn(secondary);
    control(5, 11, 9);
    control(4, 11, 0);
    control(5, 11, 127);
    require(std::abs(position(Slot::wah)) < 0.01f && std::abs(position(Slot::wah2) - 100.0f) < 0.01f
            && !processor.effectEnabled(Slot::wah) && !processor.effectEnabled(Slot::wah2),
            "Wah endpoints did not remain independent of one another and their footswitches");

    const auto saved = juce::parseXML(switches.saveAssignments()->toString());
    require(saved != nullptr, "Could not serialize wah settings");
    switches.clear(primary);
    switches.clear(secondary);
    require(switches.restoreAssignments(*saved) && switches.binding(primary).channel == 4
            && switches.binding(secondary).channel == 5, "Saved wah assignments did not round-trip");
    auto duplicate = juce::XmlElement(*saved);
    const auto* expression = duplicate.getChildByName("Expression");
    require(expression != nullptr, "Missing named expression setting");
    duplicate.addChildElement(new juce::XmlElement(*expression));
    require(!switches.restoreAssignments(duplicate) && switches.binding(primary).channel == 4,
            "Malformed expression settings changed the existing mappings");

    control(4, 11, 127, false);
    switches.clear(primary);
    runMidiTimer();
    require(position(Slot::wah) < 0.01f, "Cleared expression still applied its pending position");
    switches.learn(primary);
    control(5, 11, 47);
    require(switches.binding(secondary).kind == Kind::none && switches.binding(primary).channel == 5,
            "Reassigning a CC did not move it to the selected wah");
    const auto footswitch = MidiSwitches::rackTarget(Slot::wah);
    switches.learn(footswitch);
    control(5, 11, 127);
    require(switches.binding(primary).kind == Kind::none && switches.binding(footswitch).number == 11,
            "Expression and switch assignments did not transfer an overlapping CC");
    switches.clear(footswitch);

    switches.learn(primary);
    control(4, 11, 7);
    processor.removeEffect(Slot::wah);
    const auto afterRemoval = position(Slot::wah);
    control(4, 11, 127);
    require(position(Slot::wah) == afterRemoval && switches.binding(primary).number == 11,
            "A movement for a removed wah changed the slot or discarded its mapping");
    switches.clear(primary);
}

void testVolumeExpression(Processor& processor, juce::AudioBuffer<float>& audio)
{
    auto& switches = *processor.standaloneMidiSwitches();
    require(processor.selectFactoryPreset(0) && processor.insertEffect(Slot::noiseSuppressor),
            "Could not prepare a pre-Headland rig");
    juce::MemoryBlock previousState;
    processor.getStateInformation(previousState);
    const auto previousXml = juce::AudioProcessor::getXmlFromBinary(previousState.getData(), static_cast<int>(previousState.getSize()));
    require(previousXml && previousXml->getIntAttribute("version") == 82, "Older rigs no longer export in their existing format");

    require(processor.insertEffect(Slot::volumePedal, Slot::amp, SignalRouting::Placement::before)
            && processor.insertEffect(Slot::volumePedal2, Slot::cabinet), "Could not install Headland in two positions");
    const auto position = [&](Slot slot)
    {
        return processor.automation().getRawParameterValue(Processor::parameterId(slot, Param::volumePosition))->load();
    };
    const auto control = [&](int channel, int value)
    {
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::controllerEvent(channel, 7, value), 12);
        audio.clear();
        processor.processBlock(audio, midi);
        runMidiTimer();
    };
    require(position(Slot::volumePedal) == 100.0f && position(Slot::volumePedal2) == 100.0f,
            "Inserting Headland did not start at unity");
    switches.learn(MidiSwitches::expressionTarget(Slot::volumePedal));
    control(6, 5);
    switches.learn(MidiSwitches::expressionTarget(Slot::volumePedal2));
    control(7, 23);
    const auto assignments = switches.saveAssignments();
    require(switches.restoreAssignments(*assignments), "Volume expression could not restore its named assignments");
    control(6, 0);
    control(7, 63);
    require(position(Slot::volumePedal) == 0 && std::abs(position(Slot::volumePedal2) - 49.6f) < 0.05f,
            "Volume expression did not drive independent primary and duplicate positions");

    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    const auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
    require(xml && xml->getIntAttribute("version") == 83, "A rig with Headland did not use the new rack version");
    const auto module = processor.exportEffectPreset(Slot::volumePedal);
    require(processor.importEffectPreset(Slot::volumePedal2, module) && position(Slot::volumePedal2) == 0,
            "A Headland effect preset could not transfer its setting to the duplicate");
    require(processor.importState(previousState.getData(), static_cast<int>(previousState.getSize()))
            && !processor.routingState().chain.contains(Slot::volumePedal)
            && processor.routingState().chain.contains(Slot::noiseSuppressor) && position(Slot::volumePedal) == 100,
            "A version 82 rig did not restore its layout and default Headland position");
    require(processor.importState(saved.getData(), static_cast<int>(saved.getSize())), "Could not reopen the Headland rig");
    const auto rack = processor.routingState().chain;
    require(rack.visiblePosition(Slot::volumePedal) + 1 == rack.visiblePosition(Slot::amp)
            && rack.visiblePosition(Slot::cabinet) + 1 == rack.visiblePosition(Slot::volumePedal2)
            && position(Slot::volumePedal) == 0 && std::abs(position(Slot::volumePedal2) - 49.6f) < 0.05f,
            "Preset recall lost Headland's placement or independent settings");
}

void testExpanderRecall(Processor& processor)
{
    require(processor.selectFactoryPreset(0) && processor.insertEffect(Slot::volumePedal),
            "Could not create a version 83 rig before inserting the expander");
    juce::MemoryBlock earlier;
    processor.getStateInformation(earlier);
    const auto earlierXml = juce::AudioProcessor::getXmlFromBinary(earlier.getData(), static_cast<int>(earlier.getSize()));
    require(earlierXml && earlierXml->getIntAttribute("version") == 83, "An earlier rig no longer exports with version 83");

    require(processor.insertEffect(Slot::expander, Slot::amp, SignalRouting::Placement::before)
            && processor.duplicateEffect(Slot::expander), "Could not add two expander slots");
    const auto parameter = [&](Slot slot, Param id)
    {
        return processor.automation().getParameter(Processor::parameterId(slot, id));
    };
    const auto set = [&](Slot slot, Param id, float value)
    {
        auto* control = parameter(slot, id);
        control->setValueNotifyingHost(control->convertTo0to1(value));
    };
    const auto get = [&](Slot slot, Param id)
    {
        const auto* control = parameter(slot, id);
        return control->convertFrom0to1(control->getValue());
    };
    set(Slot::expander, Param::expanderThreshold, -34);
    set(Slot::expander, Param::expanderRange, 9);
    set(Slot::expander2, Param::expanderThreshold, -52);
    set(Slot::expander2, Param::expanderRelease, 240);
    processor.setEffectEnabled(Slot::expander2, false);
    juce::MemoryBlock current;
    processor.getStateInformation(current);
    const auto currentXml = juce::AudioProcessor::getXmlFromBinary(current.getData(), static_cast<int>(current.getSize()));
    require(currentXml && currentXml->getIntAttribute("version") == 84, "A rig with Breakline did not use version 84");

    const auto effectPreset = processor.exportEffectPreset(Slot::expander);
    require(processor.importEffectPreset(Slot::expander2, effectPreset)
            && get(Slot::expander2, Param::expanderRange) == 9 && !processor.effectEnabled(Slot::expander2),
            "An expander effect preset did not transfer controls or changed bypass");
    require(processor.importState(earlier.getData(), static_cast<int>(earlier.getSize()))
            && processor.routingState().chain.contains(Slot::volumePedal)
            && !processor.routingState().chain.contains(Slot::expander), "The version 83 rig did not migrate");
    require(processor.importState(current.getData(), static_cast<int>(current.getSize())), "Could not reopen the Breakline rig");
    const auto chain = processor.routingState().chain;
    require(chain.contains(Slot::expander) && chain.contains(Slot::expander2)
            && chain.visiblePosition(Slot::expander2) + 1 == chain.visiblePosition(Slot::amp)
            && get(Slot::expander, Param::expanderThreshold) == -34 && get(Slot::expander2, Param::expanderThreshold) == -52
            && get(Slot::expander2, Param::expanderRelease) == 240 && !processor.effectEnabled(Slot::expander2),
            "Rig recall lost Breakline's order, independent parameters, or bypass");
}

void testLimiterRecall(Processor& processor)
{
    require(processor.selectFactoryPreset(0) && processor.insertEffect(Slot::expander),
            "Could not create a version 84 rig before inserting Stonewall");
    juce::MemoryBlock earlier;
    processor.getStateInformation(earlier);
    const auto earlierXml = juce::AudioProcessor::getXmlFromBinary(earlier.getData(), static_cast<int>(earlier.getSize()));
    require(earlierXml && earlierXml->getIntAttribute("version") == 84, "Breakline rigs no longer export with version 84");

    require(processor.insertEffect(Slot::limiter, Slot::amp, SignalRouting::Placement::before)
            && processor.duplicateEffect(Slot::limiter), "Could not add two limiter slots");
    auto* drive = processor.automation().getParameter(Processor::parameterId(Slot::limiter, Param::limiterDrive));
    auto* release = processor.automation().getParameter(Processor::parameterId(Slot::limiter2, Param::limiterRelease));
    drive->setValueNotifyingHost(drive->convertTo0to1(8.0f));
    release->setValueNotifyingHost(release->convertTo0to1(185.0f));
    processor.setEffectEnabled(Slot::limiter2, false);

    juce::MemoryBlock current;
    processor.getStateInformation(current);
    const auto currentXml = juce::AudioProcessor::getXmlFromBinary(current.getData(), static_cast<int>(current.getSize()));
    require(currentXml && currentXml->getIntAttribute("version") == 85, "A rig with Stonewall did not use version 85");
    require(processor.importEffectPreset(Slot::limiter2, processor.exportEffectPreset(Slot::limiter))
            && release->convertFrom0to1(release->getValue()) == 80.0f && !processor.effectEnabled(Slot::limiter2),
            "A limiter effect preset did not transfer Release or preserve bypass");
    require(processor.importState(earlier.getData(), static_cast<int>(earlier.getSize()))
            && processor.routingState().chain.contains(Slot::expander) && !processor.routingState().chain.contains(Slot::limiter),
            "The version 84 session did not reopen with Breakline and without the new pedal");
    require(processor.importState(current.getData(), static_cast<int>(current.getSize())), "Could not reopen the Stonewall rig");
    const auto chain = processor.routingState().chain;
    require(chain.contains(Slot::limiter) && chain.contains(Slot::limiter2)
            && chain.visiblePosition(Slot::limiter2) + 1 == chain.visiblePosition(Slot::amp)
            && drive->convertFrom0to1(drive->getValue()) == 8.0f && release->convertFrom0to1(release->getValue()) == 185.0f
            && !processor.effectEnabled(Slot::limiter2), "Rig recall lost Stonewall's order, independent controls, or bypass");
}

void testCleanBoostRecall(Processor& processor)
{
    require(processor.selectFactoryPreset(0) && processor.insertEffect(Slot::limiter),
            "Could not create the version 85 rig before inserting Liftline");
    processor.splitRoutingBefore(Slot::amp);
    processor.moveEffectToSection(Slot::cabinet, ChainSection::branchB);
    const auto earlierChain = processor.routingState().chain;
    require(earlierChain.parallel.active() && earlierChain.parallel.branchB == 1,
            "Could not create a split with two populated branches");
    juce::MemoryBlock earlier;
    processor.getStateInformation(earlier);
    const auto earlierXml = juce::AudioProcessor::getXmlFromBinary(earlier.getData(), static_cast<int>(earlier.getSize()));
    require(earlierXml && earlierXml->getIntAttribute("version") == 85
            && static_cast<std::size_t>(earlierXml->getIntAttribute("parallel")) == earlierChain.parallel.encode(7),
            "An existing version 85 rig no longer exports with seven-bit split fields");

    require(processor.insertEffect(Slot::cleanBoost, Slot::amp, SignalRouting::Placement::before)
            && processor.duplicateEffect(Slot::cleanBoost), "Could not create two clean boost instances");
    auto* boost = processor.automation().getParameter(Processor::parameterId(Slot::cleanBoost, Param::cleanBoostGain));
    auto* copy = processor.automation().getParameter(Processor::parameterId(Slot::cleanBoost2, Param::cleanBoostGain));
    boost->setValueNotifyingHost(boost->convertTo0to1(12.0f));
    copy->setValueNotifyingHost(copy->convertTo0to1(3.0f));
    processor.setEffectEnabled(Slot::cleanBoost2, false);
    const auto currentChain = processor.routingState().chain;
    juce::MemoryBlock current;
    processor.getStateInformation(current);
    auto currentXml = juce::AudioProcessor::getXmlFromBinary(current.getData(), static_cast<int>(current.getSize()));
    require(currentXml && currentXml->getIntAttribute("version") == 86
            && static_cast<std::size_t>(currentXml->getIntAttribute("parallel")) == currentChain.parallel.encode(8),
            "The Liftline rig did not export with version 86 split fields");
    require(processor.importEffectPreset(Slot::cleanBoost2, processor.exportEffectPreset(Slot::cleanBoost))
            && copy->convertFrom0to1(copy->getValue()) == 12.0f && !processor.effectEnabled(Slot::cleanBoost2),
            "The boost effect preset did not copy gain while preserving bypass");
    require(processor.importState(earlier.getData(), static_cast<int>(earlier.getSize()))
            && processor.routingState().chain == earlierChain, "Version 85 split routing did not round-trip");
    require(processor.importState(current.getData(), static_cast<int>(current.getSize()))
            && processor.routingState().chain == currentChain && boost->convertFrom0to1(boost->getValue()) == 12.0f
            && copy->convertFrom0to1(copy->getValue()) == 3.0f && !processor.effectEnabled(Slot::cleanBoost2),
            "Version 86 recall lost chain placement or independent boost settings");

    constexpr ParallelSection fullBranch { 0, 0, cleanBoostSlotCount };
    currentXml->setAttribute("modules", SignalRouting::encodeMembership(slotMaskFor(cleanBoostSlotCount)));
    currentXml->setAttribute("parallel", static_cast<int>(fullBranch.encode()));
    juce::MemoryBlock fullState;
    juce::AudioProcessor::copyXmlToBinary(*currentXml, fullState);
    require(processor.importState(fullState.getData(), static_cast<int>(fullState.getSize()))
            && processor.routingState().chain.parallel == fullBranch, "A complete rack did not fit in a saved branch");
    processor.getStateInformation(fullState);
    const auto reexport = juce::AudioProcessor::getXmlFromBinary(fullState.getData(), static_cast<int>(fullState.getSize()));
    require(reexport && reexport->getIntAttribute("version") == 86
            && static_cast<std::size_t>(reexport->getIntAttribute("parallel")) == fullBranch.encode(),
            "A full branch did not survive export and recall");
}

void testAnalogChorusRecall(Processor& processor)
{
    require(processor.selectFactoryPreset(0) && processor.insertEffect(Slot::cleanBoost),
            "Could not create a version 86 rig before inserting Seaglass");
    const auto earlierChain = processor.routingState().chain;
    juce::MemoryBlock earlier;
    processor.getStateInformation(earlier);
    auto earlierXml = juce::AudioProcessor::getXmlFromBinary(earlier.getData(), static_cast<int>(earlier.getSize()));
    require(earlierXml && earlierXml->getIntAttribute("version") == 86, "Liftline rigs no longer export with version 86");
    earlierXml->setAttribute("modules", "0:0:0");
    juce::MemoryBlock invalid;
    juce::AudioProcessor::copyXmlToBinary(*earlierXml, invalid);
    require(!processor.importState(invalid.getData(), static_cast<int>(invalid.getSize()))
            && processor.routingState().chain == earlierChain, "A version 86 rig accepted a third membership word");

    require(processor.insertEffect(Slot::analogChorus, Slot::amp, SignalRouting::Placement::after)
            && processor.duplicateEffect(Slot::analogChorus), "Could not add two analog chorus slots");
    const auto set = [&](Slot slot, Param param, float value)
    {
        auto* parameter = processor.automation().getParameter(Processor::parameterId(slot, param));
        parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
    };
    const auto recalled = [&](Slot slot, Param param, float value)
    {
        const auto* parameter = processor.automation().getParameter(Processor::parameterId(slot, param));
        return std::abs(parameter->convertFrom0to1(parameter->getValue()) - value) < 0.001f;
    };
    set(Slot::analogChorus, Param::analogChorusTone, 73.0f);
    set(Slot::analogChorus2, Param::analogChorusRate, 1.80f);
    processor.setEffectEnabled(Slot::analogChorus2, false);
    const auto currentChain = processor.routingState().chain;
    juce::MemoryBlock current;
    processor.getStateInformation(current);
    const auto currentXml = juce::AudioProcessor::getXmlFromBinary(current.getData(), static_cast<int>(current.getSize()));
    require(currentXml && currentXml->getIntAttribute("version") == 87
            && currentXml->getStringAttribute("modules").endsWith(":3"),
            "Seaglass did not save both slots in the third membership word");

    require(processor.importEffectPreset(Slot::analogChorus2, processor.exportEffectPreset(Slot::analogChorus))
            && recalled(Slot::analogChorus2, Param::analogChorusTone, 73.0f) && !processor.effectEnabled(Slot::analogChorus2),
            "The analog chorus effect preset did not transfer Tone or preserve bypass");
    require(processor.importState(earlier.getData(), static_cast<int>(earlier.getSize()))
            && processor.routingState().chain == earlierChain, "Version 86 routing did not round-trip");
    require(processor.importState(current.getData(), static_cast<int>(current.getSize()))
            && processor.routingState().chain == currentChain
            && recalled(Slot::analogChorus, Param::analogChorusTone, 73.0f)
            && recalled(Slot::analogChorus2, Param::analogChorusRate, 1.80f)
            && !processor.effectEnabled(Slot::analogChorus2), "Seaglass recall lost order, independent controls, or bypass");
}

void testDimensionChorusRecall(Processor& processor)
{
    require(processor.selectFactoryPreset(0) && processor.insertEffect(Slot::analogChorus),
            "Could not create a version 87 rig before inserting Halocline");
    const auto previousChain = processor.routingState().chain;
    juce::MemoryBlock previous;
    processor.getStateInformation(previous);
    auto previousXml = juce::AudioProcessor::getXmlFromBinary(previous.getData(), static_cast<int>(previous.getSize()));
    require(previousXml && previousXml->getIntAttribute("version") == 87
            && previousXml->getStringAttribute("rackOrder").length() == 2 * analogChorusSlotCount,
            "Seaglass rigs no longer export in the version 87 layout");
    previousXml->setAttribute("modules", "0:0:4");
    juce::MemoryBlock invalid;
    juce::AudioProcessor::copyXmlToBinary(*previousXml, invalid);
    require(!processor.importState(invalid.getData(), static_cast<int>(invalid.getSize()))
            && processor.routingState().chain == previousChain, "Version 87 accepted a Halocline slot");

    require(processor.insertEffect(Slot::dimensionChorus, Slot::analogChorus, SignalRouting::Placement::after)
            && processor.duplicateEffect(Slot::dimensionChorus), "Could not add two dimension chorus slots");
    const auto width = [&](Slot slot)
    {
        return processor.automation().getParameter(Processor::parameterId(slot, Param::dimensionChorusWidth));
    };
    auto* first = width(Slot::dimensionChorus);
    auto* second = width(Slot::dimensionChorus2);
    first->setValueNotifyingHost(first->convertTo0to1(58));
    second->setValueNotifyingHost(second->convertTo0to1(28));
    processor.setEffectEnabled(Slot::dimensionChorus2, false);

    const auto currentChain = processor.routingState().chain;
    juce::MemoryBlock current;
    processor.getStateInformation(current);
    const auto currentXml = juce::AudioProcessor::getXmlFromBinary(current.getData(), static_cast<int>(current.getSize()));
    require(currentXml && currentXml->getIntAttribute("version") == 88
            && currentXml->getStringAttribute("modules").endsWith(":13"),
            "Halocline did not save both duplicate slots alongside Seaglass");
    require(processor.importEffectPreset(Slot::dimensionChorus2, processor.exportEffectPreset(Slot::dimensionChorus))
            && std::abs(second->convertFrom0to1(second->getValue()) - 58) < 0.001f
            && !processor.effectEnabled(Slot::dimensionChorus2), "Halocline effect preset did not transfer Width and preserve bypass");

    require(processor.importState(previous.getData(), static_cast<int>(previous.getSize()))
            && processor.routingState().chain == previousChain, "Version 87 routing did not round-trip");
    require(processor.importState(current.getData(), static_cast<int>(current.getSize()))
            && processor.routingState().chain == currentChain
            && std::abs(first->convertFrom0to1(first->getValue()) - 58) < 0.001f
            && std::abs(second->convertFrom0to1(second->getValue()) - 28) < 0.001f
            && !processor.effectEnabled(Slot::dimensionChorus2), "Halocline recall lost independent controls or bypass");
}

void testThroughZeroFlangerRecall(Processor& processor)
{
    require(processor.selectFactoryPreset(0) && processor.insertEffect(Slot::dimensionChorus),
            "Could not create a version 88 rig before inserting Nullwake");
    const auto base = processor.getLatencySamples();
    const auto reference = static_cast<int>(ThroughZeroFlanger::referenceDelay(48000.0));
    const auto previousChain = processor.routingState().chain;
    juce::MemoryBlock previous;
    processor.getStateInformation(previous);
    const auto previousXml = juce::AudioProcessor::getXmlFromBinary(previous.getData(), static_cast<int>(previous.getSize()));
    require(previousXml && previousXml->getIntAttribute("version") == 88, "Halocline rigs no longer use version 88");

    require(processor.insertEffect(Slot::throughZeroFlanger) && processor.getLatencySamples() == base + reference
            && processor.duplicateEffect(Slot::throughZeroFlanger) && processor.getLatencySamples() == base + 2 * reference,
            "Inserting or duplicating Nullwake did not update reported latency");
    const auto setWidth = [&](Slot slot, float width)
    {
        auto* parameter = processor.automation().getParameter(Processor::parameterId(slot, Param::throughZeroFlangerWidth));
        parameter->setValueNotifyingHost(parameter->convertTo0to1(width));
    };
    const auto hasWidth = [&](Slot slot, float width)
    {
        auto* parameter = processor.automation().getParameter(Processor::parameterId(slot, Param::throughZeroFlangerWidth));
        return std::abs(parameter->convertFrom0to1(parameter->getValue()) - width) < 0.001f;
    };
    setWidth(Slot::throughZeroFlanger, 72);
    setWidth(Slot::throughZeroFlanger2, 42);
    processor.setEffectEnabled(Slot::throughZeroFlanger2, false);
    require(processor.getLatencySamples() == base + 2 * reference, "The footswitch changed reported latency");

    const auto chain = processor.routingState().chain;
    juce::MemoryBlock current;
    processor.getStateInformation(current);
    const auto xml = juce::AudioProcessor::getXmlFromBinary(current.getData(), static_cast<int>(current.getSize()));
    require(xml && xml->getIntAttribute("version") == 89 && xml->getStringAttribute("modules").endsWith(":52"),
            "Nullwake did not save both new slots alongside Halocline");
    require(processor.importEffectPreset(Slot::throughZeroFlanger2, processor.exportEffectPreset(Slot::throughZeroFlanger))
            && hasWidth(Slot::throughZeroFlanger2, 72) && !processor.effectEnabled(Slot::throughZeroFlanger2),
            "Nullwake effect preset transfer did not preserve bypass");
    processor.removeEffect(Slot::throughZeroFlanger2);
    require(processor.getLatencySamples() == base + reference, "Removal did not release Nullwake's latency");
    processor.undoRouting();
    require(processor.getLatencySamples() == base + 2 * reference, "Undo did not restore Nullwake's latency");

    require(processor.importState(previous.getData(), static_cast<int>(previous.getSize()))
            && processor.routingState().chain == previousChain && processor.getLatencySamples() == base,
            "Version 88 recall did not restore the previous routing and latency");
    require(processor.importState(current.getData(), static_cast<int>(current.getSize()))
            && processor.routingState().chain == chain && processor.getLatencySamples() == base + 2 * reference
            && hasWidth(Slot::throughZeroFlanger, 72) && hasWidth(Slot::throughZeroFlanger2, 42)
            && !processor.effectEnabled(Slot::throughZeroFlanger2), "Nullwake lost independent controls, bypass, or latency");
}

void testMultiStagePhaserRecall(Processor& processor)
{
    require(processor.selectFactoryPreset(0) && processor.insertEffect(Slot::throughZeroFlanger),
            "Could not create a version 89 rig before inserting Facet");
    const auto previousChain = processor.routingState().chain;
    const auto latency = processor.getLatencySamples();
    juce::MemoryBlock previous;
    processor.getStateInformation(previous);
    const auto previousXml = juce::AudioProcessor::getXmlFromBinary(previous.getData(), static_cast<int>(previous.getSize()));
    require(previousXml && previousXml->getIntAttribute("version") == 89, "Nullwake rigs no longer use version 89");

    require(processor.insertEffect(Slot::multiStagePhaser) && processor.duplicateEffect(Slot::multiStagePhaser)
            && processor.getLatencySamples() == latency, "Could not add two Facet slots at the existing latency");
    const auto stages = [&](Slot slot) -> juce::AudioParameterChoice&
    {
        auto* control = dynamic_cast<juce::AudioParameterChoice*>(processor.automation().getParameter(
            Processor::parameterId(slot, Param::multiStagePhaserStages)));
        const juce::StringArray expected { "6", "8", "12" };
        require(control != nullptr && control->choices == expected, "Facet did not publish three discrete host choices");
        return *control;
    };
    auto& first = stages(Slot::multiStagePhaser);
    auto& second = stages(Slot::multiStagePhaser2);
    first.setValueNotifyingHost(first.convertTo0to1(0));
    second.setValueNotifyingHost(second.convertTo0to1(2));
    processor.setEffectEnabled(Slot::multiStagePhaser2, false);
    const auto chain = processor.routingState().chain;
    juce::MemoryBlock current;
    processor.getStateInformation(current);
    const auto xml = juce::AudioProcessor::getXmlFromBinary(current.getData(), static_cast<int>(current.getSize()));
    require(xml && xml->getIntAttribute("version") == 90 && xml->getStringAttribute("modules").endsWith(":208"),
            "Facet did not save both new slots alongside Nullwake");
    require(processor.importEffectPreset(Slot::multiStagePhaser2, processor.exportEffectPreset(Slot::multiStagePhaser))
            && second.getIndex() == 0 && !processor.effectEnabled(Slot::multiStagePhaser2),
            "Facet effect preset transfer did not restore Stages and preserve bypass");

    require(processor.importState(previous.getData(), static_cast<int>(previous.getSize()))
            && processor.routingState().chain == previousChain && processor.getLatencySamples() == latency,
            "Version 89 recall did not restore Nullwake routing and latency");
    require(processor.importState(current.getData(), static_cast<int>(current.getSize()))
            && processor.routingState().chain == chain && processor.getLatencySamples() == latency
            && first.getCurrentChoiceName() == "6" && second.getCurrentChoiceName() == "12"
            && !processor.effectEnabled(Slot::multiStagePhaser2), "Facet recall lost independent stages or bypass");
}

void testStandaloneRouting(const juce::File& folder)
{
    {
        Processor plugin;
        require(plugin.standaloneLooper() == nullptr && plugin.standaloneMidiPresets() == nullptr,
                "Standalone looper or MIDI presets were instantiated in a plug-in");
        juce::MidiBuffer midi;
        juce::AudioBuffer<float> audio(2, 64);
        audio.clear();
        const auto original = plugin.presetName();
        midi.addEvent(juce::MidiMessage::programChange(1, 1), 0);
        plugin.processBlock(audio, midi);
        runMidiTimer();
        require(plugin.presetName() == original && plugin.getNumPrograms() == 1,
                "Standalone Program Change altered the plug-in program behavior");
    }
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    Processor processor;
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    constexpr int frames = 512;
    processor.prepareToPlay(48000.0, frames);
    auto& looper = *processor.standaloneLooper();
    auto& recorder = *processor.standaloneRecorder();
    auto& audition = *processor.standalonePlayback();
    auto& click = processor.standalonePractice()->metronome();
    juce::AudioBuffer<float> audio(2, frames);
    juce::MidiBuffer midi;
    const auto playInput = [&](float value)
    {
        audio.clear();
        juce::FloatVectorOperations::fill(audio.getWritePointer(0), value, frames);
        processor.processBlockBypassed(audio, midi);
    };

    constexpr float guitar = 0.24f;
    playInput(guitar);
    click.setEnabled(true);
    require(looper.request(Command::record), "Could not start the standalone looper");
    playInput(guitar);
    require(audio.getMagnitude(0, frames) > guitar + 0.015f, "The fixture click was missing from the monitor");
    playInput(guitar);
    require(looper.request(Command::stop), "Could not finish the standalone loop");
    click.setEnabled(false);
    playInput(0.0f);

    const auto waitFor = [&](Recorder::State state)
    {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
        while (recorder.state() != state && std::chrono::steady_clock::now() < deadline)
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        require(recorder.state() == state, "Practice recording timed out during loop playback");
    };
    require(recorder.start(folder, { .savePracticeMix = true }), "Could not start a take over the loop");
    waitFor(Recorder::State::recording);
    looper.setLevel(-20.0f);
    constexpr auto loopMonitor = guitar * 0.1f;
    require(looper.request(Command::play), "Could not monitor the saved guitar loop");
    playInput(0.0f);
    for (int i = 100; i < frames; ++i)
        require(std::abs(audio.getSample(0, i) - loopMonitor) < 1.0e-6f
                && std::abs(audio.getSample(1, i) - loopMonitor) < 1.0e-6f,
                "The loop captured the click or did not apply the selected level");
    const auto output = processor.meters().output;
    require(std::abs(output[0].peak - loopMonitor) < 1.0e-6f && std::abs(output[1].peak - loopMonitor) < 1.0e-6f,
            "The output meter did not reflect the loop level");
    recorder.stop();
    waitFor(Recorder::State::saved);
    const auto take = recorder.latestTake();
    require(take && take->frames == frames && take->hasPracticeMix, "The take over the loop did not save its practice mix");
    for (const auto& file : { take->dryFile(), take->wetFile(), take->practiceMixFile() })
    {
        auto reader = AudioFilePlayer::openReader(file);
        juce::AudioBuffer<float> saved(2, frames);
        require(reader && reader->read(&saved, 0, frames, 0, true, true), "Could not read the take over the loop");
        const auto expected = file == take->practiceMixFile() ? loopMonitor : 0.0f;
        require(std::abs(saved.getMagnitude(0, frames) - expected) < 4.0e-7f,
                "The loop reached the wrong Recorder tap");
    }

    require(audition.load(take->dryFile()).wasOk() && audition.play(), "Could not audition the take over the loop");
    playInput(0.0f);
    require(looper.status().state == State::stopped && looper.status().length == 2 * frames
            && audio.getMagnitude(0, frames) < 1.0e-6f,
            "Auditioning a take played or discarded the loop");
    audition.pause();
    require(looper.request(Command::clear), "Could not clear the standalone loop before checking tempo");
    playInput(0.0f);
    processor.setLocalTempo(93.0);
    looper.setBarQuantization(true);
    require(looper.request(Command::record), "Could not start the quantized standalone loop");
    playInput(guitar);
    require(looper.request(Command::play), "Could not queue the standalone loop bar end");
    playInput(guitar);
    require(looper.status().queuedEnd == 123871, "The looper did not use the standalone tempo");
    testMidiFootswitches(processor, audio);
    testMidiLearn(processor, audio);
    testRigMidiLearn(processor, audio);
    testProgramChange(processor, audio);
    testUserPresetProgramChange(processor, audio, folder);
    testWahExpression(processor, audio);
    testVolumeExpression(processor, audio);
    testExpanderRecall(processor);
    testLimiterRecall(processor);
    testCleanBoostRecall(processor);
    testAnalogChorusRecall(processor);
    testDimensionChorusRecall(processor);
    testThroughZeroFlangerRecall(processor);
    testMultiStagePhaserRecall(processor);
    cyfrin::test::digitalDelayRecall(processor);
    cyfrin::test::toneStackEqualizerRecall(processor);
    cyfrin::test::octaverRecall(processor);
    cyfrin::test::pitchShifterRecall(processor);
    cyfrin::test::detuneRecall(processor);
    cyfrin::test::harmonizerRecall(processor);
    cyfrin::test::expressionPitchRecall(processor, audio, runMidiTimer);
    cyfrin::test::polyphonicPitchRecall(processor);
    cyfrin::test::freezeRecall(processor, audio, runMidiTimer);
    cyfrin::test::swellRecall(processor);
    cyfrin::test::feedbackSimulatorRecall(processor);
    cyfrin::test::guitarSynthRecall(processor);
    cyfrin::test::stereoWidthRecall(processor);
    cyfrin::test::phaseInverterRecall(processor);
    cyfrin::test::branchMixerRecall(processor);
    cyfrin::test::abyRecall(processor);
    cyfrin::test::stereoBalanceRecall(processor);
    cyfrin::test::oversamplingRecall(processor);
    processor.releaseResources();
}

void testLiveMonitorMute(const juce::File& folder)
{
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    Processor processor;
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    constexpr int frames = 512;
    constexpr float guitar = 0.23f;
    processor.prepareToPlay(48000.0, frames);
    auto& looper = *processor.standaloneLooper();
    auto& recorder = *processor.standaloneRecorder();
    juce::AudioBuffer<float> audio(2, frames);
    juce::MidiBuffer midi;
    const auto render = [&]
    {
        audio.clear();
        juce::FloatVectorOperations::fill(audio.getWritePointer(0), guitar, frames);
        processor.processBlockBypassed(audio, midi);
    };
    render();
    require(looper.request(Command::record), "Could not prepare a loop for Live mute");
    render();
    render();
    require(looper.request(Command::play), "Could not start loop playback before the Live mute");
    render();
    const auto loop = looper.status();
    require(loop.state == State::playing && audio.getMagnitude(0, frames) > guitar * 1.5f,
            "The Live mute fixture did not mix the running loop");

    const auto waitFor = [&](Recorder::State state)
    {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
        while (recorder.state() != state && std::chrono::steady_clock::now() < deadline)
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        require(recorder.state() == state, "The recording over Live mute timed out");
    };
    require(recorder.start(folder, { .savePracticeMix = true }), "Could not start a take during Live mute");
    waitFor(Recorder::State::recording);
    processor.setMonitorMuted(true);
    render();
    require(audio.getSample(0, 0) > guitar && audio.getSample(0, frames - 1) == 0
            && audio.getSample(1, frames - 1) == 0, "Live monitor mute did not ramp both channels to silence");
    require(processor.selectFactoryPreset(1) && processor.monitorMuted(), "A preset recall cleared the monitor mute");
    render();
    const auto mutedMeters = processor.meters();
    require(audio.getMagnitude(0, frames) == 0 && mutedMeters.output[0].peak == 0 && mutedMeters.output[1].peak == 0
            && mutedMeters.input[0].peak > 0 && looper.status().state == State::playing
            && looper.status().length == loop.length, "Live mute interrupted the loop, the input, or the output meters");
    recorder.stop();
    waitFor(Recorder::State::saved);
    const auto take = recorder.latestTake();
    require(take && take->frames == 2 * frames, "Muted monitor did not preserve both recording blocks");
    for (const auto& file : { take->dryFile(), take->wetFile(), take->practiceMixFile() })
    {
        auto reader = AudioFilePlayer::openReader(file);
        juce::AudioBuffer<float> recorded(2, 2 * frames);
        require(reader && reader->read(&recorded, 0, 2 * frames, 0, true, true)
                && recorded.getMagnitude(frames, frames) > 0.1f, "The monitor mute silenced a saved recording stream");
    }
    processor.setMonitorMuted(false);
    render();
    require(std::abs(audio.getSample(0, 0)) < 0.01f, "Unmuting did not start with a ramp");
    require(audio.getMagnitude(0, frames / 2, frames / 2) > guitar && looper.status().state == State::playing,
            "Unmuting did not restore audible output with the loop still running");
    processor.releaseResources();
}
} // namespace

void runLooperTests(const juce::File& folder)
{
    testTransport();
    testCapacity();
    testBarQuantization();
    testTempoSync();
    testOverdubHistory();
    testPlaybackLevel();
    testLoopExport(folder);
    testStandaloneRouting(folder);
    testLiveMonitorMute(folder);
}
