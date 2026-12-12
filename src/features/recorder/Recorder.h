#pragma once

#include "core/audio/Tempo.h"
#include "features/recorder/RecordingWaveform.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <thread>

namespace cyfrin
{
// One audio producer and one disk writer. Public transport commands run on the message thread.
class Recorder final
{
public:
    enum class State { idle, opening, countingIn, recording, paused, stopping, limit, overrun, deviceChanged, saved, failed };

    struct StartOptions
    {
        std::function<juce::Result()> cueBacking {};
        int countInBeats = 0;
        double tempo = defaultTempo;
        bool savePracticeMix = false;
    };

    struct Block
    {
        int countInFrames = 0;
        int linkedFrames = 0;
        bool startsCountIn = false;
        double countInTempo = defaultTempo;
        bool capturesPracticeMix = false;
    };

    struct Take
    {
        juce::File folder;
        std::int64_t frames = 0;
        int sampleRate = 0;
        bool hasPracticeMix = false;

        juce::File dryFile() const { return folder.getChildFile("Dry DI.wav"); }
        juce::File wetFile() const { return folder.getChildFile("Processed.wav"); }
        juce::File practiceMixFile() const { return folder.getChildFile("Practice Mix.wav"); }
        double seconds() const noexcept { return static_cast<double>(frames) / sampleRate; }
    };

    Recorder() = default;
    ~Recorder();

    void prepare(double rate, int dryChannels, int wetChannels) noexcept;
    void deviceStopped() noexcept;
    bool start(const juce::File& parent) { return start(parent, {}); }
    bool start(const juce::File& parent, StartOptions options);
    void togglePause() noexcept;
    void stop() noexcept;
    State state() const noexcept { return status.load(); }
    bool ready() const noexcept { return deviceFormat.load() != 0; }
    bool isRecordingWithBacking() const noexcept { return busy(state()) && linkedBacking.load(); }
    int countInBeatsRemaining() const noexcept { return remainingBeats.load(std::memory_order_relaxed); }
    static bool busy(State state) noexcept;
    double elapsedSeconds() const noexcept;
    void copyWaveformTo(RecordingWaveform::Preview& destination) const { waveform.copyTo(destination); }
    std::optional<Take> latestTake() const;
    juce::String notice() const;

    Block beginBlock(const juce::AudioBuffer<float>& buffer) noexcept;
    // Copy the rig output. Practice-mix blocks remain in flight until the monitor tap is copied.
    void endBlock(const juce::AudioBuffer<float>& buffer) noexcept;
    // When a block captures the practice mix, finish it after backing playback and before the click.
    void endPracticeMixBlock(const juce::AudioBuffer<float>& buffer) noexcept;

private:
    static constexpr int fifoFrames = 65536;
    static constexpr int processedChannel = 2, practiceMixChannel = 4, practiceMixChannels = 2;
    static constexpr int maximumMinutes = 30;
    static constexpr int maximumCountInBeats = 8;
    static bool processesAudio(State state) noexcept { return state == State::countingIn || state == State::recording; }
    static bool accepting(State state) noexcept;
    void requestStop(State reason) noexcept;
    void saveTake(juce::File parent);
    void complete(State finalState, juce::String message, std::optional<Take> take = {});
    void copy(const juce::AudioBuffer<float>& buffer, int firstChannel, int channels) noexcept;
    void commitBlock() noexcept;

    juce::AudioBuffer<float> samples { practiceMixChannel + practiceMixChannels, fifoFrames };
    juce::AbstractFifo fifo { fifoFrames };
    RecordingWaveform waveform;
    std::thread writer;
    std::atomic<State> status { State::idle };
    std::atomic<unsigned> deviceFormat { 0 };
    std::atomic<int> takeRate { 0 };
    std::atomic<int> captured { 0 };
    // The second status check in beginBlock and this flag let the writer drain an in-flight block on stop.
    std::atomic<bool> copying { false };
    std::atomic<bool> linkedBacking { false };
    std::atomic<int> remainingBeats { 0 };
    double countInTempo = defaultTempo, framesPerBeat = 0.0;
    int countInBeats = 0, countInFrames = 0, remainingCountInFrames = 0;
    unsigned takeFormat = 0;
    int rawChannels = 0, processedChannels = 0;
    bool recordPracticeMix = false;
    int captureOffset = 0;
    int firstStart = 0, firstCount = 0, secondStart = 0, secondCount = 0;
    mutable std::mutex resultMutex;
    std::optional<Take> lastTake;
    juce::String lastNotice;
};
} // namespace cyfrin
