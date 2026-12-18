#include "apps/plugin/Processor.h"
#include "features/practice/PracticeSession.h"
#include "features/practice/PracticeSessionFile.h"
#include "features/recorder/Recorder.h"
#include "features/recorder/TakeLibrary.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <stdexcept>
#include <thread>

namespace
{
using namespace cyfrin;
using namespace std::chrono_literals;

void require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

void waitUntil(auto condition, const char* message)
{
    const auto deadline = std::chrono::steady_clock::now() + 3s;
    while (!condition())
    {
        require(std::chrono::steady_clock::now() < deadline, message);
        std::this_thread::sleep_for(2ms);
    }
}

juce::File makeBackingTrack(const juce::File& folder, juce::AudioFormat& format, const char* name, int frames = 96000)
{
    const auto file = folder.getChildFile(name);
    std::unique_ptr<juce::OutputStream> output = file.createOutputStream();
    require(output != nullptr, "Could not open backing fixture");
    auto writer = format.createWriterFor(output, juce::AudioFormatWriterOptions{}
        .withSampleRate(48000.0).withNumChannels(2).withBitsPerSample(24));
    require(writer != nullptr, "Could not write backing fixture");
    juce::AudioBuffer<float> audio(2, frames);
    for (int i = 0; i < frames; ++i)
    {
        audio.setSample(0, i, i < frames / 2 ? 0.4f : -0.2f);
        audio.setSample(1, i, i < frames / 2 ? -0.3f : 0.35f);
    }
    require(writer->writeFromAudioSampleBuffer(audio, 0, frames), "Could not save backing fixture");
    return file;
}

void testTransport(const juce::File& folder, const juce::File& wave, const juce::File& flac)
{
    PracticeSession session;
    auto& track = session.backingTrack();
    require(session.importBackingTrack(wave), "Could not schedule backing track import");
    waitUntil([&] { return !session.isImporting(); }, "Backing track import timed out");
    require(session.importStatus().file == wave && track.duration() == 2.0, "Imported track has the wrong file or duration");
    require(!track.play(), "Playback started before the audio device was available");

    constexpr int block = 512;
    session.prepare(block, 48000.0);
    session.setBackingLevel(-6.0f);
    session.setGuitarLevel(-6.0f);
    juce::AudioBuffer<float> audio(2, block * 2);
    const auto mix = [&]
    {
        for (int channel = 0; channel < audio.getNumChannels(); ++channel)
            juce::FloatVectorOperations::fill(audio.getWritePointer(channel), 0.2f, audio.getNumSamples());
        session.mix(audio);
    };
    require(track.play(), "The backing track did not start");
    mix();
    mix();
    const auto gain = juce::Decibels::decibelsToGain(-6.0f);
    require(std::abs(audio.getSample(0, 900) - gain * 0.6f) < 1.0e-5f
            && std::abs(audio.getSample(1, 900) + gain * 0.1f) < 1.0e-5f,
            "Stereo backing and live guitar did not apply independent level controls");

    const auto broken = folder.getChildFile("corrupt.wav");
    require(broken.replaceWithText("invalid"), "Could not prepare invalid audio");
    require(session.importBackingTrack(broken), "Could not schedule invalid-file test");
    waitUntil([&] { return !session.isImporting(); }, "Invalid track import timed out");
    const auto invalid = session.importStatus();
    require(invalid.file == wave && invalid.error.isNotEmpty() && track.isPlaying(),
            "Invalid audio replaced or stopped the active backing track");

    track.pause();
    const auto paused = track.position();
    mix();
    mix();
    require(!track.isPlaying() && paused > 0.0 && track.position() == paused && audio.getSample(0, 900) == 0.2f,
            "Pause did not hold the playhead and restore live guitar monitoring");
    require(track.play(), "Could not resume the paused track");
    mix();
    require(track.position() > paused, "Resume did not advance from the paused position");

    track.seek(1.25);
    require(std::abs(track.position() - 1.25) < 0.001, "Seek position did not update");
    waitUntil([&]
    {
        mix();
        return std::abs(audio.getSample(0, 900)) < 1.0e-5f
            && std::abs(audio.getSample(1, 900) - 0.55f * gain) < 1.0e-5f;
    }, "The playhead did not seek to the second part of the track");

    const auto beforeDisconnect = track.position();
    session.release();
    require(!track.isPrepared() && !track.isPlaying() && !track.play(), "Device disconnect left playback active");
    session.prepare(block, 44100.0);
    require(session.importStatus().file == wave && track.position() == beforeDisconnect && track.play(),
            "Changing audio devices lost the file or playhead");
    waitUntil([&]
    {
        mix();
        return track.position() > beforeDisconnect
            && std::abs(audio.getSample(1, 1010) - 0.55f * gain) < 1.0e-4f;
    }, "Resampled playback did not resume correctly");
    track.stop();
    require(!track.isPlaying() && track.position() == 0.0, "Stop did not rewind");
    require(session.importBackingTrack(flac), "Could not schedule FLAC import");
    waitUntil([&] { return !session.isImporting(); }, "FLAC import timed out");
    require(session.importStatus().file == flac && track.duration() == 2.0 && !track.isPlaying(),
            "FLAC import did not replace the track at the start position");
    session.setGuitarLevel(-60.0f);
    session.setBackingLevel(0.0f);
    require(track.play(), "Could not play imported FLAC");
    audio.setSize(1, 2 * block);
    mix();
    mix();
    require(std::abs(audio.getSample(0, 900) - 0.05f) < 1.0e-4f, "Mono backing playback lost one stereo channel");
    track.seek(1.99);
    waitUntil([&]
    {
        mix();
        return !track.isPlaying() && track.position() == track.duration();
    }, "Playback did not stop at the end");
}

/// Verify a device-frame rest across irregular callbacks and the step request at a slower second boundary.
void testRehearsal(const juce::File& wave)
{
    AudioFilePlayer track;
    track.prepare(257, 48000);
    require(track.load(wave).wasOk() && track.setLoop(AudioFilePlayer::LoopRegion { 0.975, 1.025 }).wasOk()
        && track.setRehearsal(1, 0) && track.play(), "Could not start rehearsal loop");
    juce::AudioBuffer<float> output(2, 257);
    for (int frame = 0; frame < 50800;)
    {
        const int count = std::min(257, 50800 - frame);
        track.render(output, count);
        for (int i = 0; i < count; ++i)
        {
            const int sample = frame + i;
            if (sample >= 2400 && sample < 50400)
                require(output.getSample(0, i) == 0.0f, "Rest was not silent");
            if (sample == 50600)
                require(std::abs(output.getSample(0, i) - 0.4f) < 0.0001f, "Loop did not resume after rest");
        }
        frame += count;
    }
    track.stop();
    require(track.setPlaybackSettings({ 0.5f, 0, false }).wasOk() && track.setRehearsal(0, 2) && track.play(),
            "Cannot start slow loop");
    for (int frame = 0; frame < 9600; frame += 257)
    {
        require(!track.wantsFasterLoop(), "Speed increased before two passes");
        track.render(output, std::min(257, 9600 - frame));
    }
    require(track.wantsFasterLoop() && track.setPlaybackSettings({ 0.55f, 0, false }).wasOk()
        && !track.wantsFasterLoop() && std::abs(track.position() - 0.975) < 1e-6, "Speed step lost A");
    track.stop();
    require(track.cueForRecording().wasOk(), "Cannot cue recording after practice");
    for (int i = 0; i < 60; ++i)
        track.render(output, 257, AudioFilePlayer::Playback::recording);
    require(!track.wantsFasterLoop() && !track.resting(), "Practice settings escaped into linked recording");
}

void testLoopSelection(const juce::File& wave, const juce::File& flac)
{
    PracticeSession session;
    auto& track = session.backingTrack();
    constexpr int block = 257;
    constexpr int period = 2400;
    constexpr double a = 0.975, b = 1.025;
    session.prepare(block, 48000.0);
    require(session.importBackingTrack(wave), "Could not import the loop fixture");
    waitUntil([&] { return !session.isImporting(); }, "Loop fixture import timed out");

    require(!session.setLoopSelection({ {}, b, true }), "The loop accepted B without A");
    require(session.setLoopSelection({ a, {}, false }) && session.importStatus().loop.a == a,
            "Could not mark A");
    require(!session.setLoopSelection({ a, 1.0, true }) && !session.importStatus().loop.enabled,
            "The loop accepted a region shorter than 50 ms");
    const auto waitForLoop = [&] { waitUntil([&] { return !session.isUpdatingLoop(); }, "Loop update timed out"); };
    track.seek(1.5);
    require(session.setLoopSelection({ a, b, true }), "Could not enable the loop");
    waitForLoop();
    require(session.importStatus().loop.enabled && std::abs(track.position() - a) < 1.0e-6,
            "The loop did not move a playhead outside the region to A");

    juce::AudioBuffer<float> output(2, block);
    require(track.play(), "Could not play the loop");
    for (int start = 0; start < period * 5;)
    {
        const auto count = std::min(block, period * 5 - start);
        track.render(output, count);
        for (int i = 0; i < count; ++i)
        {
            const auto phase = (start + i) % period;
            const auto distance = std::min(phase, period - 1 - phase);
            const auto gain = distance < 96
                ? 0.5 * (1.0 - std::cos(juce::MathConstants<double>::pi * distance / 96.0)) : 1.0;
            const auto firstHalf = phase < period / 2;
            require(std::abs(output.getSample(0, i) - gain * (firstHalf ? 0.4 : -0.2)) < 1.0e-4
                    && std::abs(output.getSample(1, i) - gain * (firstHalf ? -0.3 : 0.35)) < 1.0e-4,
                    "Loop playback changed the source, duration or fade at a boundary");
        }
        require(track.isPlaying() && track.position() >= a - 1.0e-6 && track.position() < b,
                "The playhead left the loop during playback");
        start += count;
    }

    require(session.importBackingTrack(wave.getSiblingFile("Missing.wav")),
            "Could not schedule invalid import while looping");
    waitUntil([&] { return !session.isImporting(); }, "Invalid loop fixture import timed out");
    require(session.importStatus().loop.enabled && track.isPlaying(), "Invalid import interrupted loop playback");

    track.stop();
    require(!track.isPlaying() && std::abs(track.position() - a) < 1.0e-6, "Stop did not return to A");
    track.seek(0.4);
    require(std::abs(track.position() - a) < 1.0e-6, "Seek escaped the loop");
    session.release();
    session.prepare(block, 44100.0);
    require(session.importStatus().loop.enabled && track.play(), "Changing sample rate lost the loop");
    bool wrapped = false;
    for (int i = 0; i < 28; ++i)
    {
        const auto previous = track.position();
        track.render(output, block);
        const auto current = track.position();
        wrapped |= current < previous;
        require(track.isPlaying() && current >= a - 1.0e-6 && current < b,
                "Loop playback escaped the marks at 44.1 kHz");
    }
    require(wrapped, "Resampled playback did not wrap");
    track.pause();
    const auto paused = track.position();
    require(session.setLoopSelection({ a, b, false }), "Could not disable the loop");
    waitForLoop();
    const auto loop = session.importStatus().loop;
    require(!loop.enabled && loop.a == a && loop.b == b && track.position() == paused,
            "Disabling the loop lost the marks or moved the playhead");
    require(session.setLoopSelection({}) && !session.importStatus().loop.a && !session.importStatus().loop.b,
            "Clearing the loop kept its marks");

    require(session.setLoopSelection({ a, b, true }), "Could not re-enable the loop");
    waitForLoop();
    require(session.importBackingTrack(flac), "Could not replace the looped track");
    waitUntil([&] { return !session.isImporting(); }, "Replacement loop fixture import timed out");
    const auto replacement = session.importStatus();
    require(replacement.file == flac && !replacement.loop.a && !replacement.loop.b && !replacement.loop.enabled,
            "A new track inherited the previous track's loop");
}

void testPlaybackSpeed(const juce::File& wave, const juce::File& flac, bool keepPitch, std::int16_t semitones)
{
    PracticeSession session;
    auto& track = session.backingTrack();
    constexpr int block = 257;
    constexpr double rate = 48000.0;
    const auto setPlayback = [&](AudioFilePlayer::PlaybackSettings settings)
    {
        require(session.setPlaybackSettings(settings), "Could not schedule playback settings");
        waitUntil([&] { return !session.isUpdatingPlayback(); }, "Playback update timed out");
    };
    const auto playbackAt = [&](float speed)
    {
        return AudioFilePlayer::PlaybackSettings { .speed = speed, .semitones = semitones, .keepPitch = keepPitch };
    };
    setPlayback(playbackAt(0.5f));
    require(session.importBackingTrack(wave), "Could not import speed test fixture");
    waitUntil([&] { return !session.isImporting(); }, "Speed test import timed out");
    session.prepare(block, rate);
    const auto imported = track.playbackSettings();
    require(imported.speed == 0.5f && imported.keepPitch == keepPitch && imported.semitones == semitones
            && track.duration() == 2.0, "Import or device setup lost the playback settings");

    juce::AudioBuffer<float> output(2, block);
    require(track.play(), "Could not start half-speed playback");
    for (int i = 0; i < 8; ++i)
        track.render(output, block);
    require(std::abs(track.position() - 8 * block * 0.5 / rate) < 0.0002
            && std::abs(output.getSample(0, block - 1) - 0.4f) < 0.0001f,
            "Half-speed playback did not advance in source time");

    constexpr double cue = 1.25;
    track.seek(cue);
    setPlayback(playbackAt(1.5f));
    require(track.isPlaying() && track.playbackSettings().speed == 1.5f && track.position() == cue,
            "A live speed change did not retain the cue and play state");
    track.render(output, block);
    require(std::abs(track.position() - (cue + block * 1.5 / rate)) < 0.0002
            && std::abs(output.getSample(0, block - 1) + 0.2f) < 0.0001f
            && std::abs(output.getSample(1, block - 1) - 0.35f) < 0.0001f,
            "The new speed did not resume stereo playback from the cue");
    const auto beforeToggle = track.position();
    auto settings = playbackAt(1.5f);
    settings.keepPitch = !keepPitch;
    setPlayback(settings);
    require(track.playbackSettings().keepPitch != keepPitch && track.position() == beforeToggle && track.isPlaying(),
            "Toggling Keep pitch moved or stopped the backing track");
    settings.keepPitch = keepPitch;
    settings.semitones = static_cast<std::int16_t>(semitones == 0 ? -7 : 0);
    setPlayback(settings);
    require(track.playbackSettings().semitones == settings.semitones && track.position() == beforeToggle && track.isPlaying(),
            "Transposing the backing track moved the cue or stopped playback");
    setPlayback(playbackAt(1.5f));
    setPlayback(playbackAt(0.0f));
    require(track.isPlaying() && track.playbackSettings().speed == 1.5f && session.importStatus().error.isNotEmpty(),
            "An invalid speed changed playback");
    settings.semitones = AudioFilePlayer::maximumTranspose + 1;
    setPlayback(settings);
    require(track.isPlaying() && track.playbackSettings().semitones == semitones && session.importStatus().error.isNotEmpty(),
            "An out-of-range transposition changed playback");

    constexpr double a = 0.95, b = 1.05;
    require(session.setLoopSelection({ a, b, true }), "Could not loop the fast backing track");
    waitUntil([&] { return !session.isUpdatingLoop(); }, "Speed test loop setup timed out");
    int wraps = 0;
    for (int i = 0; i < 46; ++i)
    {
        const auto previous = track.position();
        track.render(output, block);
        const auto current = track.position();
        require(current >= a - 0.0001 && current < b, "A sped-up loop left the source marker range");
        wraps += current < previous ? 1 : 0;
        std::this_thread::sleep_for(1ms);
    }
    require(wraps == 3, "The loop did not wrap at the faster rate");
    track.pause();
    const auto held = track.position();
    setPlayback(playbackAt(0.75f));
    session.release();
    session.prepare(block, 44100.0);
    const auto selection = session.importStatus().loop;
    require(selection.enabled && selection.a == a && selection.b == b && track.position() == held
            && track.playbackSettings().speed == 0.75f && track.playbackSettings().keepPitch == keepPitch
            && track.playbackSettings().semitones == semitones && !track.isPlaying(),
            "A speed or device change lost the paused position, loop or pitch setting");
    track.stop();
    require(std::abs(track.position() - a) < 0.0001, "Stop at an adjusted speed did not return to A");

    require(session.importBackingTrack(flac), "Could not import a replacement track at the selected speed");
    waitUntil([&] { return !session.isImporting(); }, "Replacement track import timed out");
    const auto replacement = track.playbackSettings();
    require(session.importStatus().file == flac && replacement.speed == 0.75f && replacement.keepPitch == keepPitch
            && replacement.semitones == semitones
            && !session.importStatus().loop.enabled
            && track.position() == 0.0, "Replacing the track did not keep the speed preference and clear the previous loop");
}

void testPlaybackPitch(const juce::File& mp3)
{
    AudioFilePlayer track;
    constexpr int block = 257;
    struct Setting { AudioFilePlayer::PlaybackSettings playback; double rate; };
    constexpr std::array settings {
        Setting { { .speed = 0.5f }, 48000.0 },
        Setting { { .speed = 1.5f }, 48000.0 },
        Setting { { .speed = 0.5f, .keepPitch = true }, 44100.0 },
        Setting { { .speed = 1.5f, .keepPitch = true }, 48000.0 },
        Setting { { .semitones = 7 }, 44100.0 },
        Setting { { .semitones = -12 }, 48000.0 },
        Setting { { .speed = 0.5f, .semitones = 12, .keepPitch = true }, 48000.0 },
        Setting { { .speed = 1.5f, .semitones = -12, .keepPitch = true }, 44100.0 },
        Setting { { .speed = 0.75f, .semitones = 5 }, 44100.0 }
    };
    struct Tone
    {
        int firstCrossing = -1, lastCrossing = -1, crossings = 0;
        float previous = 0.0f;
    };
    require(track.load(mp3).wasOk(), "Could not load the pitch fixture");
    juce::AudioBuffer<float> output(2, block);
    for (const auto& setting : settings)
    {
        track.pause();
        track.prepare(block, setting.rate);
        require(track.setPlaybackSettings(setting.playback).wasOk(), "Could not set speed and pitch for the tone test");
        track.seek(0.15);
        require(track.cueForRecording().wasOk(), "Could not cue MP3 at the test speed");
        std::array<Tone, 2> tones {};
        for (int start = 0; start < block * 32; start += block)
        {
            track.render(output, block, AudioFilePlayer::Playback::recording);
            for (int channel = 0; channel < output.getNumChannels(); ++channel)
            {
                auto& tone = tones[static_cast<std::size_t>(channel)];
                for (int i = 0; i < block; ++i)
                {
                    const auto sample = output.getSample(channel, i);
                    if (tone.previous < 0.0f && sample >= 0.0f)
                    {
                        if (tone.firstCrossing == -1)
                            tone.firstCrossing = start + i;
                        tone.lastCrossing = start + i;
                        ++tone.crossings;
                    }
                    tone.previous = sample;
                }
            }
            std::this_thread::sleep_for(1ms);
        }
        const auto pitchScale = (setting.playback.keepPitch ? 1.0 : setting.playback.speed)
            * std::exp2(setting.playback.semitones / 12.0);
        for (std::size_t channel = 0; channel < tones.size(); ++channel)
        {
            const auto& tone = tones[channel];
            require(tone.crossings > 10, "Stretched backing lost part of the stereo signal");
            const auto measured = setting.rate * (tone.crossings - 1) / (tone.lastCrossing - tone.firstCrossing);
            const auto target = (channel == 0 ? 440.0 : 660.0) * pitchScale;
            if (std::abs(measured - target) >= 2.0)
                throw std::runtime_error("Pitch " + std::to_string(measured) + " Hz did not match " + std::to_string(target)
                    + " Hz at " + std::to_string(setting.playback.semitones) + " semitones");
        }
        const auto expected = 0.15 + block * 32 * setting.playback.speed / setting.rate;
        if (std::abs(track.position() - expected) >= 0.0003)
            throw std::runtime_error("Playback position " + std::to_string(track.position())
                + " did not reach " + std::to_string(expected) + " at speed " + std::to_string(setting.playback.speed));
    }

    track.seek(track.duration() - 0.025);
    require(track.cueForRecording().wasOk(), "Could not cue the tail of the stretched track");
    for (int i = 0; i < 16 && track.isPlaying(AudioFilePlayer::Playback::recording); ++i)
        track.render(output, block, AudioFilePlayer::Playback::recording);
    require(!track.isPlaying(AudioFilePlayer::Playback::recording) && track.position() == track.duration(),
            "The stretched track did not stop at its original end");
}

std::unique_ptr<Processor> makeStandaloneProcessor()
{
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    auto processor = std::make_unique<Processor>();
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    return processor;
}

void verifyQuietTake(const Recorder& recorder, int frames)
{
    const auto take = recorder.latestTake();
    require(take && take->frames == frames, "The guitar take lost or gained frames");
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    const auto files = { take->dryFile(), take->wetFile() };
    for (const auto& file : files)
    {
        std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
        require(reader && reader->lengthInSamples == frames, "The guitar stem was missing or had the wrong length");
        juce::AudioBuffer<float> stem(static_cast<int>(reader->numChannels), frames);
        require(reader->read(&stem, 0, frames, 0, true, true), "Could not read guitar stem");
        require(stem.getMagnitude(0, frames) < 1.0e-6f, "The monitor backing track leaked into the guitar recording");
    }
}

void testPracticeSessionPersistence(const juce::File& folder, const juce::File& wave)
{
    const auto project = folder.getChildFile("practice project");
    const auto trackFile = project.getChildFile("audio").getChildFile("Backing.wav");
    const auto sessions = project.getChildFile("sessions");
    require(trackFile.getParentDirectory().createDirectory().wasOk() && sessions.createDirectory().wasOk()
            && wave.copyFileTo(trackFile), "Could not prepare a practice project");
    const auto saved = sessions.getChildFile("Warmup.cyfrinpractice");
    const auto disabledLoop = sessions.getChildFile("Markers only.cyfrinpractice");
    constexpr double cursor = 0.42;
    const PracticeSession::LoopSelection loop { 0.2, 0.9, true };
    const AudioFilePlayer::PlaybackSettings playback { .speed = 0.75f, .semitones = 5, .keepPitch = true };
    const auto wait = [](const PracticeSession& session)
    {
        waitUntil([&] { return !session.isChangingTrack(); }, "Practice session operation timed out");
    };
    {
        PracticeSession session;
        session.prepare(512, 48000.0);
        require(session.importBackingTrack(trackFile), "Could not import the session track");
        wait(session);
        require(session.setLoopSelection(loop), "Could not set the session loop");
        wait(session);
        require(session.setPlaybackSettings(playback), "Could not set session playback options");
        wait(session);
        session.setBackingLevel(-18.5f);
        session.setGuitarLevel(-4.2f);
        auto& player = session.backingTrack();
        player.seek(cursor);
        require(player.play() && session.saveSession(saved), "Could not save the playing practice session");
        wait(session);
        require(player.isPlaying() && session.importStatus().error.isEmpty() && saved.existsAsFile(),
                "Saving a session failed or interrupted playback");
        player.pause();
        require(session.setLoopSelection({ loop.a, loop.b, false }), "Could not disable the saved loop");
        wait(session);
        require(session.saveSession(disabledLoop), "Could not save disabled loop markers");
        wait(session);
        require(session.importStatus().error.isEmpty() && disabledLoop.existsAsFile(), "Could not save the second session");
    }

    const auto relocated = folder.getChildFile("moved practice project");
    require(project.moveFileTo(relocated), "Could not move the practice project for its portability test");
    const auto reopenedFile = relocated.getChildFile("sessions").getChildFile(saved.getFileName());
    const auto reopenedTrack = relocated.getChildFile("audio").getChildFile(trackFile.getFileName());
    PracticeSession restored;
    auto& player = restored.backingTrack();
    require(restored.openSession(reopenedFile), "Could not open a practice session before device setup");
    wait(restored);
    const auto opened = restored.importStatus();
    const auto settings = player.playbackSettings();
    require(opened.file == reopenedTrack && opened.sessionFile == reopenedFile && opened.error.isEmpty(),
            "The session did not resolve its backing track after being moved");
    require(opened.loop.a == loop.a && opened.loop.b == loop.b && opened.loop.enabled
            && settings.speed == playback.speed && settings.semitones == playback.semitones && settings.keepPitch
            && restored.backingLevel() == -18.5f && restored.guitarLevel() == -4.2f
            && std::abs(player.position() - cursor) < 5.0e-5 && !player.isPlaying(),
            "The session did not restore its transport and monitor settings while paused");
    restored.prepare(512, 44100.0);
    require(std::abs(player.position() - cursor) < 5.0e-5 && player.play(), "Device setup did not preserve the restored position");
    juce::AudioBuffer<float> output(2, 512);
    output.clear();
    restored.mix(output);
    require(player.position() > cursor && output.getMagnitude(0, 512) > 0.001f,
            "The restored backing track did not play from its saved cue");
    player.seek(1.2);
    require(std::abs(player.position() - *loop.b) < 0.0001, "The restored active loop did not constrain the playhead");

    const auto assertRejected = [&](const juce::File& invalid)
    {
        require(restored.openSession(invalid), "Could not submit the invalid session");
        wait(restored);
        const auto previous = restored.importStatus();
        require(previous.error.isNotEmpty() && previous.revision == opened.revision
                && previous.file == reopenedTrack && previous.sessionFile == reopenedFile && player.isPlaying()
                && player.playbackSettings().semitones == playback.semitones && restored.backingLevel() == -18.5f,
                "A failed session open changed the currently playing practice session");
    };
    const auto malformed = relocated.getChildFile("Malformed.cyfrinpractice");
    require(malformed.replaceWithText("{invalid JSON"), "Could not create a broken session fixture");
    assertRejected(malformed);
    const auto invalid = relocated.getChildFile("Invalid.cyfrinpractice");
    PracticeSession::SessionSettings candidate { trackFile, loop, playback, cursor, 0.0f, 0.0f };
    require(writePracticeSession(invalid, candidate).wasOk(), "Could not create a session with missing backing audio");
    assertRejected(invalid);
    candidate.backingTrack = reopenedTrack;
    candidate.loop.b = 3.0;
    require(writePracticeSession(invalid, candidate).wasOk(), "Could not create a session with an invalid loop");
    assertRejected(invalid);

    require(restored.openSession(reopenedFile.getSiblingFile(disabledLoop.getFileName())), "Could not reopen the disabled loop session");
    wait(restored);
    const auto markers = restored.importStatus().loop;
    player.seek(1.2);
    require(markers.a == loop.a && markers.b == loop.b && !markers.enabled && !player.isPlaying()
            && std::abs(player.position() - 1.2) < 5.0e-5,
            "Restoring disabled loop markers activated the loop or started playback");
}

void testRelinkPracticeBacking(const juce::File& folder, const juce::File& wave)
{
    const auto stalePath = folder.getChildFile("Original backing.wav");
    const auto moved = folder.getChildFile("Moved audio").getChildFile("Renamed backing.wav");
    const auto saved = folder.getChildFile("Relink rehearsal.cyfrinpractice");
    const PracticeSession::SessionSettings settings { stalePath, { 0.3, 1.1, true }, { 0.8f, -4, true }, 0.62, -21.0f, -8.0f };
    require(moved.getParentDirectory().createDirectory().wasOk() && wave.copyFileTo(stalePath)
            && writePracticeSession(saved, settings).wasOk() && stalePath.moveFileTo(moved), "Could not prepare a session with moved audio");

    PracticeSession practice;
    practice.prepare(512, 48000.0);
    const auto wait = [&] { waitUntil([&] { return !practice.isChangingTrack(); }, "Relink operation timed out"); };
    require(practice.importBackingTrack(wave), "Could not import the active track for the relink test");
    wait();
    auto& player = practice.backingTrack();
    player.seek(0.1);
    require(player.play() && practice.openSession(saved), "Could not open the session with moved audio");
    const auto requirePending = [&]
    {
        wait();
        const auto status = practice.importStatus();
        require(status.missingBacking && status.missingBacking->sessionFile == saved && status.missingBacking->trackFile == stalePath,
                "The failed open lost the session or original backing path needed to relink");
        require(status.error.isNotEmpty() && status.file == wave && status.sessionFile == juce::File {} && player.isPlaying()
                && std::abs(player.position() - 0.1) < 1.0e-5 && practice.backingLevel() == -12.0f,
                "A failed relink changed the active playback or session");
    };
    requirePending();
    const auto corrupt = folder.getChildFile("Unreadable replacement.wav");
    require(corrupt.replaceWithText("invalid audio") && practice.relinkBackingTrack(corrupt), "Could not submit the invalid audio relink");
    requirePending();
    juce::WavAudioFormat wav;
    const auto tooShort = makeBackingTrack(folder, wav, "Short replacement.wav", 12000);
    require(practice.relinkBackingTrack(tooShort), "Could not submit the replacement shorter than the saved loop");
    requirePending();

    require(practice.relinkBackingTrack(moved), "Could not relink the moved backing track");
    wait();
    const auto linked = practice.importStatus();
    const auto playback = player.playbackSettings();
    require(linked.error.isEmpty() && !linked.missingBacking && linked.file == moved && linked.sessionFile == saved
            && linked.loop.a == settings.loop.a && linked.loop.b == settings.loop.b && linked.loop.enabled
            && playback.speed == settings.playback.speed && playback.semitones == settings.playback.semitones && playback.keepPitch
            && practice.backingLevel() == settings.backingLevel && practice.guitarLevel() == settings.guitarLevel
            && std::abs(player.position() - settings.position) < 1.0e-5 && !player.isPlaying(),
            "Relink did not restore the complete saved setup at its cue");
    PracticeSession::SessionSettings onDisk;
    require(readPracticeSession(saved, onDisk).wasOk() && onDisk.backingTrack == stalePath && !practice.relinkBackingTrack(corrupt),
            "Relink rewrote the saved path before Save session or left the recovery request active");
    require(practice.saveSession(saved), "Could not save the relinked session");
    wait();
    PracticeSession reopened;
    require(practice.importStatus().error.isEmpty() && reopened.openSession(saved), "Could not reopen the saved relink");
    waitUntil([&] { return !reopened.isChangingTrack(); }, "Reopen after relink timed out");
    require(reopened.importStatus().file == moved && reopened.importStatus().error.isEmpty() && !reopened.importStatus().missingBacking,
            "Saving and reopening forgot the replacement path");
}

juce::AudioBuffer<float> readPracticeMix(const Recorder& recorder, int frames)
{
    const auto take = recorder.latestTake();
    require(take && take->hasPracticeMix && take->frames == frames, "The practice mix was not saved with its take");
    const auto reader = openTakeStem(take->practiceMixFile());
    require(reader && reader->numChannels == 2 && reader->sampleRate == take->sampleRate && reader->lengthInSamples == frames,
            "The practice mix did not preserve the take's format and length");
    juce::AudioBuffer<float> audio(2, frames);
    require(reader->mapEntireFile() && reader->read(&audio, 0, frames, 0, true, true), "Could not read the saved practice mix");
    return audio;
}

void testMetronomeTiming()
{
    Metronome click;
    juce::AudioBuffer<float> audio;
    constexpr double bpm = 137.5;
    constexpr int beats = 9;
    constexpr std::array blockSizes { 1, 127, 513, 769, 40 };
    for (const auto rate : { 44100.0, 96000.0 })
    {
        click.prepare(rate);
        click.setEnabled(true);
        click.setLevel(-12.0f);
        const auto period = 60.0 * rate / bpm;
        const auto frames = static_cast<int>(std::ceil((beats - 0.5) * period));
        std::array<float, beats> peaks {};
        int found = 0, lastAudible = -1;
        std::size_t block = 0;
        for (int offset = 0; offset < frames;)
        {
            const auto count = std::min(frames - offset, blockSizes[block++ % blockSizes.size()]);
            audio.setSize(2, count);
            audio.clear();
            click.mix(audio, bpm);
            for (int i = 0; i < count; ++i)
            {
                const auto sample = audio.getSample(0, i);
                require(sample == audio.getSample(1, i), "The stereo metronome was not centred");
                if (std::abs(sample) <= 1.0e-6f)
                    continue;
                const auto position = offset + i;
                if (lastAudible < 0 || position - lastAudible > 4096)
                {
                    require(found < beats && std::abs(position - (std::ceil(found * period) + 1)) <= 1,
                            "The metronome drifted across callback boundaries");
                    ++found;
                }
                lastAudible = position;
                peaks[static_cast<std::size_t>(found - 1)] =
                    std::max(peaks[static_cast<std::size_t>(found - 1)], std::abs(sample));
            }
            offset += count;
        }
        require(found == beats && peaks[0] > 1.25f * peaks[1] && peaks[4] == peaks[0]
                && peaks[8] == peaks[0] && click.activeBeat() == 1, "The accent did not repeat every four beats");
    }

    click.prepare(48000.0);
    audio.setSize(1, 6000);
    audio.clear();
    require(click.mix(audio, 120.0) && click.activeBeat() == 1, "The mono metronome did not start on beat one");
    audio.setSize(1, 9000);
    audio.clear();
    require(!click.mix(audio, 240.0) && click.activeBeat() == 1, "A tempo edit did not preserve the beat phase");
    audio.setSize(1, 512);
    audio.clear();
    require(click.mix(audio, 240.0) && click.activeBeat() == 2 && audio.getMagnitude(0, 512) > 0.04f,
            "The next beat did not use the new tempo");
    click.setEnabled(false);
    audio.clear();
    require(!click.mix(audio, 240.0) && click.activeBeat() == 0, "The metronome did not stop");
    click.setLevel(Metronome::minimumLevel);
    click.setEnabled(true);
    click.mix(audio, 240.0);
    require(audio.getMagnitude(0, 512) == 0.0f && click.activeBeat() == 1,
            "A muted metronome emitted a click or failed to restart the bar");
    click.release();
    require(!click.isPrepared() && click.activeBeat() == 0 && !click.mix(audio, 240.0),
            "Releasing the device left the metronome active");
}

void testMetronomeRecording(const juce::File& folder)
{
    auto processor = makeStandaloneProcessor();
    processor->setLocalTempo(100.0);
    processor->tapLocalTempo(5000.0);
    require(processor->displayTempo() == 100.0, "One tap changed the tempo");
    processor->tapLocalTempo(5500.0);
    require(processor->displayTempo() == 120.0, "A half-second tap did not set 120 BPM");
    processor->tapLocalTempo(5600.0);
    processor->tapLocalTempo(8000.0);
    require(processor->displayTempo() == 120.0, "Out-of-range taps changed the tempo");
    processor->tapLocalTempo(8800.0);
    require(processor->displayTempo() == 75.0, "Tap tempo did not recover after a pause");

    constexpr int block = 512;
    processor->prepareToPlay(48000.0, block);
    auto& recorder = *processor->standaloneRecorder();
    processor->standalonePractice()->metronome().setEnabled(true);
    require(recorder.start(folder, { .savePracticeMix = true }), "Could not start recording with the metronome");
    waitUntil([&] { return recorder.state() == Recorder::State::recording; }, "Metronome take did not start");

    juce::MidiBuffer midi;
    juce::AudioBuffer<float> audio(2, block);
    audio.clear();
    processor->processBlock(audio, midi);
    const auto peak = audio.getMagnitude(0, block);
    require(peak > 0.05f && std::abs(processor->meters().output[0].peak - peak) < 1.0e-6f,
            "The metronome was missing from the output or meter");
    recorder.stop();
    waitUntil([&] { return recorder.state() == Recorder::State::saved; }, "Metronome take did not save");
    verifyQuietTake(recorder, block);
    require(readPracticeMix(recorder, block).getMagnitude(0, block) < 1.0e-6f,
            "The metronome leaked into the practice mix");

    auto& audition = *processor->standalonePlayback();
    require(audition.load(recorder.latestTake()->dryFile()).wasOk() && audition.play(), "Could not audition the test take");
    audio.clear();
    processor->processBlock(audio, midi);
    require(audio.getMagnitude(0, block) < 1.0e-6f, "The metronome played over the saved take preview");
    processor->releaseResources();
}

void verifyRecordingIsolation(const juce::File& folder, const juce::File& wave)
{
    auto processor = makeStandaloneProcessor();
    constexpr int block = 512;
    processor->prepareToPlay(48000.0, block);
    auto* practice = processor->standalonePractice();
    auto* recorder = processor->standaloneRecorder();
    require(practice && recorder && practice->importBackingTrack(wave), "Standalone practice import failed");
    practice->setGuitarLevel(-6.0f);
    waitUntil([&] { return !practice->isImporting(); }, "Standalone practice import timed out");
    require(practice->setLoopSelection({ 0.1, 0.18, true }), "Could not loop the backing track before recording");
    waitUntil([&] { return !practice->isUpdatingLoop(); }, "Recording loop setup timed out");
    require(practice->backingTrack().play() && recorder->start(folder, { .savePracticeMix = true, .saveBackingTrack = true }),
            "Could not record while the backing track played");
    waitUntil([&] { return recorder->state() == Recorder::State::recording; }, "Could not start recording");

    juce::AudioBuffer<float> audio(2, block);
    juce::MidiBuffer midi;
    for (int i = 0; i < 8; ++i)
    {
        audio.clear();
        processor->processBlockBypassed(audio, midi);
    }
    require(audio.getMagnitude(0, block) > 0.08f, "The backing track was not audible at the standalone output");
    const auto backingMeters = processor->meters();
    require(backingMeters.output[0].peak > backingMeters.output[1].peak, "The backing fixture needs unequal channel levels");
    for (int channel = 0; channel < audio.getNumChannels(); ++channel)
    {
        const auto level = backingMeters.output[static_cast<std::size_t>(channel)];
        require(std::abs(level.peak - audio.getMagnitude(channel, 0, block)) < 1.0e-6f
                && std::abs(level.rms - audio.getRMSLevel(channel, 0, block)) < 1.0e-6f,
                "The output meter did not follow the backing track on its own channel");
    }
    constexpr float guitar = 0.2f;
    juce::FloatVectorOperations::fill(audio.getWritePointer(0), guitar, block);
    processor->processBlockBypassed(audio, midi);
    const auto monoInput = processor->meters().input;
    require(monoInput[0].peak > 0.0f && monoInput[1].peak == 0.0f && monoInput[1].rms == 0.0f,
            "Duplicating mono guitar for stereo processing also duplicated its input meter");
    recorder->stop();
    waitUntil([&] { return recorder->state() == Recorder::State::saved; }, "Could not save guitar take while practicing");
    const auto take = recorder->latestTake();
    const auto mix = readPracticeMix(*recorder, 9 * block);
    require(take && take->hasBackingTrack, "The independent backing stem was not saved");
    const auto backingReader = openTakeStem(take->backingFile());
    juce::AudioBuffer<float> backing(2, 9 * block);
    require(backingReader && backingReader->numChannels == 2 && backingReader->sampleRate == 48000
        && backingReader->lengthInSamples == backing.getNumSamples() && backingReader->mapEntireFile()
        && backingReader->read(&backing, 0, backing.getNumSamples(), 0, true, true)
        && std::abs(backing.getSample(0, 9 * block - 1) - 0.4f) < 1.0e-6f,
        "The backing stem included guitar or monitor gain, or lost alignment with the take");
    const auto expectedLevel = guitar * juce::Decibels::decibelsToGain(-6.0f)
        + 0.4f * juce::Decibels::decibelsToGain(practice->backingLevel());
    require(std::abs(mix.getSample(0, 9 * block - 1) - expectedLevel) < 1.0e-5f,
            "The practice mix missed the guitar or backing monitor level");
    for (int channel = 0; channel < 2; ++channel)
        for (int i = 0; i < block; ++i)
            require(std::abs(mix.getSample(channel, 8 * block + i) - audio.getSample(channel, i)) < 3.0e-7f,
                    "The saved practice mix differed from the independently playing backing monitor");
    for (const auto& stem : { take->dryFile(), take->wetFile() })
    {
        const auto reader = openTakeStem(stem);
        juce::AudioBuffer<float> captured(2, 9 * block);
        require(reader && reader->mapEntireFile() && reader->read(&captured, 0, 9 * block, 0, true, true)
                && captured.getMagnitude(0, 8 * block) < 1.0e-6f
                && std::abs(captured.getSample(0, 9 * block - 1) - guitar) < 3.0e-7f,
                "Backing playback or monitor gain changed an original guitar stem");
    }
    const auto takes = scanSavedTakes(folder);
    require(std::any_of(takes.begin(), takes.end(), [&](const auto& saved)
        { return saved.folder == take->folder && saved.hasPracticeMix && saved.hasBackingTrack; }),
        "The take browser did not rediscover the practice mix and backing stem");
    require(recorder->start(folder, { .saveBackingTrack = true }), "Could not start a backing-stem take without the monitor mix");
    waitUntil([&] { return recorder->state() == Recorder::State::recording; }, "Independent backing recording did not start");
    audio.clear();
    processor->processBlockBypassed(audio, midi);
    recorder->stop();
    waitUntil([&] { return recorder->state() == Recorder::State::saved; }, "Independent backing recording did not finish");
    const auto backingTake = recorder->latestTake();
    require(backingTake && backingTake->hasBackingTrack && !backingTake->hasPracticeMix && backingTake->frames == block,
            "Recording the backing stem required the optional monitor mix");
    processor->releaseResources();
}

void testLinkedRecording(const juce::File& folder, const juce::File& mp3)
{
    auto processor = makeStandaloneProcessor();
    constexpr int block = 512;
    constexpr double rate = 48000.0;
    processor->prepareToPlay(rate, block);
    auto& practice = *processor->standalonePractice();
    auto& recorder = *processor->standaloneRecorder();
    auto& track = practice.backingTrack();
    require(practice.importBackingTrack(mp3), "Could not schedule MP3 import");
    waitUntil([&] { return !practice.isImporting(); }, "MP3 import timed out");
    require(practice.importStatus().file == mp3 && track.duration() >= 1.0, "MP3 input was not decoded");
    const auto invalid = folder.getChildFile("Invalid.mp3");
    require(invalid.replaceWithText("Invalid MP3 fixture") && practice.importBackingTrack(invalid),
            "Could not schedule invalid MP3 import");
    waitUntil([&] { return !practice.isImporting(); }, "Invalid MP3 import timed out");
    require(practice.importStatus().file == mp3 && practice.importStatus().error.isNotEmpty(),
            "Invalid MP3 replaced the playable backing track");
    practice.setBackingLevel(0.0f);

    juce::AudioBuffer<float> audio(2, block);
    juce::MidiBuffer midi;
    const auto processSilentGuitar = [&]
    {
        audio.clear();
        processor->processBlock(audio, midi);
    };

    require(track.cueForRecording().wasOk(), "Could not cue linked playback");
    processSilentGuitar();
    require(track.position() == 0.0 && audio.getMagnitude(0, block) < 1.0e-6f,
            "The cued backing track played before recording started");

    constexpr double start = 0.8;
    track.seek(start);
    require(recorder.start(folder, { .cueBacking = [&track] { return track.cueForRecording(); } }),
            "Could not start linked recording");
    waitUntil([&] { return recorder.state() == Recorder::State::recording; }, "Linked recording did not start");
    require(recorder.isRecordingWithBacking(), "The linked backing transport was not locked to the take");
    processSilentGuitar();
    const auto firstPosition = track.position();
    require(std::abs(firstPosition - (start + block / rate)) < 0.0002 && audio.getMagnitude(0, block) > 0.03f
                && audio.getMagnitude(1, 0, block) > 0.02f,
            "The MP3 did not play from the cue on the first captured block");

    recorder.togglePause();
    processSilentGuitar();
    processSilentGuitar();
    require(track.position() == firstPosition && audio.getMagnitude(0, block) < 1.0e-6f,
            "Pausing the recording did not hold and mute the backing track");
    recorder.togglePause();
    processSilentGuitar();
    const auto endPosition = track.position();
    require(std::abs(endPosition - (firstPosition + block / rate)) < 0.0002 && audio.getMagnitude(0, block) > 0.03f,
            "Resuming the recording did not resume the backing track");
    recorder.stop();
    waitUntil([&] { return recorder.state() == Recorder::State::saved; }, "Linked guitar take did not save");
    processSilentGuitar();
    require(!recorder.isRecordingWithBacking() && track.position() == endPosition && audio.getMagnitude(0, block) < 1.0e-6f,
            "Stopping the recording did not stop the backing track");
    verifyQuietTake(recorder, 2 * block);
    require(!recorder.latestTake()->hasPracticeMix && !recorder.latestTake()->practiceMixFile().exists(),
            "A take with mix saving disabled wrote a practice mix");

    require(recorder.start(folder), "Could not start a take with the link disabled");
    waitUntil([&] { return recorder.state() == Recorder::State::recording; }, "Unlinked guitar take did not start");
    processSilentGuitar();
    require(track.position() == endPosition && audio.getMagnitude(0, block) < 1.0e-6f,
            "An unlinked take restarted the previous backing track");
    recorder.stop();
    waitUntil([&] { return recorder.state() == Recorder::State::saved; }, "Unlinked guitar take did not save");
    processor->releaseResources();
}

void testLinkedCountIn(const juce::File& folder, const juce::File& wave)
{
    auto processor = makeStandaloneProcessor();
    constexpr int block = 509, beats = 8;
    constexpr double rate = 48000.0, countTempo = 320.0, cue = 0.4;
    constexpr float speed = 0.75f;
    constexpr int period = static_cast<int>(rate * 60.0 / countTempo);
    constexpr int countInFrames = beats * period;
    constexpr int takeStart = countInFrames % block;
    static_assert(takeStart > 0);
    processor->prepareToPlay(rate, block);
    processor->setLocalTempo(countTempo);
    auto& recorder = *processor->standaloneRecorder();
    auto& practice = *processor->standalonePractice();
    auto& track = practice.backingTrack();
    require(practice.importBackingTrack(wave), "Could not import count-in backing track");
    waitUntil([&] { return !practice.isImporting(); }, "Count-in backing import timed out");
    require(practice.setPlaybackSettings({ .speed = speed, .semitones = 5, .keepPitch = true }),
            "Could not stretch and transpose the linked backing track");
    waitUntil([&] { return !practice.isUpdatingPlayback(); }, "Count-in backing playback update timed out");
    practice.setBackingLevel(0.0f);
    track.seek(cue);
    require(recorder.start(folder, { .cueBacking = [&track] { return track.cueForRecording(); },
                                      .countInBeats = beats, .tempo = processor->displayTempo(), .savePracticeMix = true,
                                      .saveBackingTrack = true }),
            "Could not arm the count-in");
    waitUntil([&] { return recorder.state() == Recorder::State::countingIn; }, "Count-in did not start");
    require(recorder.countInBeatsRemaining() == beats, "Two bars did not start with eight beats left");

    juce::AudioBuffer<float> audio(2, block);
    juce::MidiBuffer midi;
    const auto processSilentGuitar = [&]
    {
        audio.clear();
        processor->processBlock(audio, midi);
    };
    const auto positionBeforeCount = track.position();
    int clicks = 0, lastAudible = -period;
    for (int start = 0; start <= countInFrames; start += block)
    {
        processSilentGuitar();
        const auto count = std::min(block, countInFrames - start);
        for (int i = 0; i < count; ++i)
        {
            if (std::abs(audio.getSample(0, i)) <= 1.0e-6f)
                continue;
            const auto position = start + i;
            if (position - lastAudible > period / 2)
            {
                require(std::abs(position - (clicks * period + 1)) <= 1,
                        "The count-in click did not land on the selected beat");
                ++clicks;
            }
            lastAudible = position;
        }
        if (count == block)
            require(recorder.state() == Recorder::State::countingIn && recorder.elapsedSeconds() == 0.0
                    && track.position() == positionBeforeCount, "Recording or backing advanced before the first downbeat");
        // A tempo edit while counting must affect subsequent playback rather than the armed count.
        if (start == 0)
            processor->setLocalTempo(160.0);
    }
    constexpr auto captured = block - takeStart;
    require(clicks == beats && !practice.metronome().isEnabled(), "The count-in did not play eight cues with Practice click off");
    require(recorder.state() == Recorder::State::recording && recorder.elapsedSeconds() == captured / rate
            && std::abs(track.position() - (cue + speed * captured / rate)) < 0.0002,
            "Recording and backing did not advance from the same frame");
    require(audio.getMagnitude(0, takeStart) < 1.0e-6f && audio.getMagnitude(takeStart, captured) > 0.08f,
            "The linked backing did not start at the boundary within the callback");
    juce::AudioBuffer<float> expectedMix(2, captured + block);
    for (int channel = 0; channel < 2; ++channel)
        expectedMix.copyFrom(channel, 0, audio, channel, takeStart, captured);
    const auto pausedPosition = track.position();
    recorder.togglePause();
    processSilentGuitar();
    require(recorder.elapsedSeconds() == captured / rate && track.position() == pausedPosition,
            "The paused practice mix advanced the capture or backing cue");
    recorder.togglePause();
    processSilentGuitar();
    for (int channel = 0; channel < 2; ++channel)
        expectedMix.copyFrom(channel, captured, audio, channel, 0, block);
    recorder.stop();
    waitUntil([&] { return recorder.state() == Recorder::State::saved; }, "Counted take did not save");
    verifyQuietTake(recorder, captured + block);
    const auto mix = readPracticeMix(recorder, captured + block);
    const auto backingStem = openTakeStem(recorder.latestTake()->backingFile());
    juce::AudioBuffer<float> unscaledBacking(2, captured + block);
    require(backingStem && backingStem->lengthInSamples == captured + block && backingStem->mapEntireFile()
        && backingStem->read(&unscaledBacking, 0, captured + block, 0, true, true)
        && unscaledBacking.getMagnitude(0, captured) > 0.08f,
        "The backing stem included paused or count-in frames, or was silent on the downbeat");
    for (int channel = 0; channel < 2; ++channel)
        for (int i = 0; i < mix.getNumSamples(); ++i)
            require(std::abs(mix.getSample(channel, i) - expectedMix.getSample(channel, i)) < 3.0e-7f,
                    "The practice mix did not start at the downbeat or omit the paused interval");

    const auto saved = recorder.latestTake()->folder;
    const auto folders = folder.findChildFiles(juce::File::findDirectories, false).size();
    require(recorder.start(folder, { .cueBacking = [&track] { return track.cueForRecording(); },
                                      .countInBeats = 4, .tempo = countTempo, .savePracticeMix = true }),
            "Could not arm a count-in to cancel");
    waitUntil([&] { return recorder.state() == Recorder::State::countingIn; }, "Cancellable count-in did not start");
    processSilentGuitar();
    const auto canceledCue = track.position();
    recorder.stop();
    waitUntil([&] { return recorder.state() == Recorder::State::idle; }, "Canceling the count-in did not return to idle");
    processSilentGuitar();
    require(audio.getMagnitude(0, block) < 1.0e-6f && track.position() == canceledCue
            && recorder.latestTake()->folder == saved && folder.findChildFiles(juce::File::findDirectories, false).size() == folders,
            "Canceling a count-in left a recording or backing playback running");
    processor->releaseResources();
}
} // namespace

void runPracticeTests(const juce::File& folder, const juce::File& mp3)
{
    juce::WavAudioFormat wavFormat;
    juce::FlacAudioFormat flacFormat;
    const auto wave = makeBackingTrack(folder, wavFormat, "Practice.wav");
    const auto flac = makeBackingTrack(folder, flacFormat, "Practice.flac");
    {
        using Channel = PracticeSession::MixerChannel;
        PracticeSession session;
        session.prepare(256, 48000.0);
        session.setMixerEnabled(true);
        session.setMixerSettings(Channel::guitar, { 0.0f, 1.0f, false, true });
        session.setMasterLimiter(true);
        juce::AudioBuffer<float> mix(2, 2048);
        const auto fill = [&]
        {
            for (int channel = 0; channel < 2; ++channel)
                juce::FloatVectorOperations::fill(mix.getWritePointer(channel), 1.2f, mix.getNumSamples());
        };
        fill();
        require(session.mix(mix) && mix.getSample(0, 2047) == 0.0f
            && std::abs(mix.getSample(1, 2047) - juce::Decibels::decibelsToGain(-3.0f)) < 1.0e-5f,
            "The recorder mixer did not pan guitar or limit the master");
        const auto peak = session.mixerMeter(Channel::master);
        require(peak.peak >= 1.19f && peak.rms > 0.6f, "The mixer did not report signal and clipping levels");
        session.setMixerSettings(Channel::master, { 0.0f, 0.0f, true, false });
        fill();
        require(session.mix(mix) && mix.getSample(1, 2047) == 0.0f, "The mixer did not mute the master");

        PracticeSession restored;
        require(restored.restoreMixer(session.snapshotMixer()).wasOk() && restored.isMixerEnabled() && restored.masterLimiter()
            && restored.mixerSettings(Channel::guitar).pan == 1.0f && restored.mixerSettings(Channel::guitar).solo
            && restored.mixerSettings(Channel::master).mute, "Could not restore mixer settings");
        require(restored.restoreMixer("{\"version\":1}").failed() && restored.mixerSettings(Channel::master).mute,
            "An invalid mixer snapshot changed the active mix");
    }
    testTransport(folder, wave, flac);
    testPracticeSessionPersistence(folder, wave);
    testRelinkPracticeBacking(folder, wave);
    testLoopSelection(wave, flac);
    testRehearsal(wave);
    testPlaybackSpeed(wave, flac, false, 0);
    testPlaybackSpeed(wave, flac, true, 0);
    testPlaybackSpeed(wave, flac, true, 7);
    testPlaybackPitch(mp3);
    testMetronomeTiming();
    testMetronomeRecording(folder);
    verifyRecordingIsolation(folder, wave);
    testLinkedRecording(folder, mp3);
    testLinkedCountIn(folder, wave);
}
