#pragma once

#include "core/audio/Tempo.h"
#include "features/recorder/PerformanceVideo.h"
#include "features/recorder/RecordingWaveform.h"
#include "features/recorder/TakeAutomation.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <atomic>
#include <array>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <thread>

namespace cyfrin
{
struct RigInputTap;
// One audio producer and one disk writer. Public transport commands run on the message thread.
class Recorder final
{
public:
    enum class State { idle, opening, countingIn, recording, paused, stopping, limit, overrun, lowStorage, deviceChanged,
                       exportingVideo, saved, failed };

    struct StartOptions
    {
        std::function<juce::Result()> cueBacking {};
        int countInBeats = 0;
        double tempo = defaultTempo;
        bool savePracticeMix = false;
        std::optional<VideoOptions> video;
        bool saveBackingTrack = false;
        juce::MemoryBlock rigState;
        int bitsPerSample = 24;
        juce::String mixerState;
        bool saveMicrophone = false;
        bool saveDry = true, saveProcessed = true;
        bool saveInputGainDI = false;
    };

    struct Block
    {
        int countInFrames = 0;
        int linkedFrames = 0;
        bool startsCountIn = false;
        double countInTempo = defaultTempo;
        bool capturesPracticeMix = false;
        bool capturesBackingTrack = false;
    };

    struct Take
    {
        juce::File folder;
        std::int64_t frames = 0;
        int sampleRate = 0;
        bool hasPracticeMix = false;
        bool hasBackingTrack = false;
        bool hasMicrophone = false;
        bool hasDry = true, hasProcessed = true;
        bool hasCameraMicrophone = false;
        bool hasInputGainDI = false;
        bool canRecoverCameraMicrophone = false;

        juce::File dryFile() const { return folder.getChildFile("Dry DI.wav"); }
        juce::File wetFile() const { return folder.getChildFile("Processed.wav"); }
        juce::File practiceMixFile() const { return folder.getChildFile("Practice Mix.wav"); }
        juce::File backingFile() const { return folder.getChildFile("Backing Track.wav"); }
        juce::File microphoneFile() const { return folder.getChildFile("Microphone.wav"); }
        juce::File cameraMicrophoneFile() const { return folder.getChildFile("Camera Microphone.wav"); }
        juce::File inputGainFile() const { return folder.getChildFile("Input Gain DI.wav"); }
        juce::File rigFile() const { return folder.getChildFile("Rig.cyfrin"); }
        juce::File mixerFile() const { return folder.getChildFile("Mixer.json"); }
        juce::File automationFile() const { return folder.getChildFile("Rig Automation.json"); }
        juce::File videoFile() const { return folder.getChildFile("Performance.mp4"); }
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
    bool retryVideoExport(const Take& take);
    bool retryCameraMicrophone(const Take& take);
    bool exportReampedVideo(const Take& take, const juce::File& reamp, std::optional<float> backingLevelDb = {},
                             std::optional<float> microphoneLevelDb = {}, std::optional<float> cameraMicLevelDb = {});
    bool deliverVideo(const Take& take, const juce::File& destination, VideoDelivery settings);
    void cancelVideoExport() noexcept;
    bool isCancelingVideoExport() const noexcept { return exportCanceled.load(std::memory_order_relaxed); }
    float videoExportProgress() const noexcept { return exportProgress.load(std::memory_order_relaxed); }
    State state() const noexcept { return status.load(); }
    bool ready() const noexcept { return deviceFormat.load() != 0; }
    bool canUseMicrophone() const noexcept { return (deviceFormat.load(std::memory_order_relaxed) & 3u) == 2; }
    void setMicrophoneInputEnabled(bool enabled) noexcept { microphoneInput.store(enabled, std::memory_order_relaxed); }
    bool isMicrophoneInputEnabled() const noexcept { return microphoneInput.load(std::memory_order_relaxed) && canUseMicrophone(); }
    bool isRecordingWithBacking() const noexcept { return busy(state()) && linkedBacking.load(); }
    bool isCapturingVideo() const noexcept
    {
        return videoActive.load(std::memory_order_relaxed) && !videoLost.load(std::memory_order_relaxed);
    }
    int countInBeatsRemaining() const noexcept { return remainingBeats.load(std::memory_order_relaxed); }
    static bool busy(State state) noexcept;
    double elapsedSeconds() const noexcept;
    void copyWaveformTo(RecordingWaveform::Preview& destination) const { waveform.copyTo(destination); }
    std::optional<Take> latestTake() const;
    juce::String notice() const;

    Block beginBlock(const juce::AudioBuffer<float>& buffer) noexcept;
    RigInputTap inputGainTap() noexcept;
    void captureRigAutomation(const Values& primary, const Values& duplicates, const RackPlayback& playback,
                              double tempo, bool bypass) noexcept;
    void noteRigAsset(Slot slot, const juce::File& source, CabinetVoicing cabinet);
    // Copy the rig output. Monitor taps extend the lifetime of the current FIFO reservation.
    void endBlock(const juce::AudioBuffer<float>& buffer) noexcept;
    void copyBacking(const juce::AudioBuffer<float>& buffer, int offset, int frames) noexcept;
    // Finish after backing playback and before the click.
    void endMonitorBlock(const juce::AudioBuffer<float>& buffer) noexcept;

private:
    static constexpr int fifoFrames = 65536;
    static constexpr int processedChannel = 2, practiceMixChannel = 4, practiceMixChannels = 2;
    static constexpr int backingChannel = 6, backingChannels = 2;
    static constexpr int microphoneChannel = 8;
    static constexpr int inputGainChannel = 9;
    static constexpr int maximumMinutes = 30;
    static constexpr int maximumCountInBeats = 8;
    static bool processesAudio(State state) noexcept { return state == State::countingIn || state == State::recording; }
    static bool accepting(State state) noexcept;
    void requestStop(State reason) noexcept;
    void saveTake(juce::File parent, const std::optional<VideoOptions>& video,
                  const juce::MemoryBlock& rigState, int bitsPerSample, const juce::String& mixerState);
    bool startSavedVideoExport(std::function<juce::Result()> job, juce::String outputName);
    ExportControl videoExportControl();
    juce::Result exportVideo(const Take& take);
    void complete(State finalState, juce::String message, std::optional<Take> take = {});
    void copy(const juce::AudioBuffer<float>& buffer, int firstChannel, int channels, int inputChannel = 0) noexcept;
    void commitBlock() noexcept;
    void stampVideoBlock(int bufferFrames, int offset, int frames, unsigned revision) noexcept;

    juce::AudioBuffer<float> samples { inputGainChannel + 2, fifoFrames };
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
    std::atomic<bool> videoActive { false }, closing { false };
    std::atomic<bool> videoLost { false };
    std::atomic<bool> microphoneInput { false };
    std::atomic<bool> exportCanceled { false };
    std::atomic<float> exportProgress { 0.0f };
    std::atomic<unsigned> videoRevision { 0 };
    // Written by the audio thread and read only once the final in-flight block has drained.
    std::array<VideoSpan, maximumVideoSpans> videoSpans {};
    std::size_t videoSpanCount = 0;
    unsigned lastVideoRevision = 0;
    bool videoTimingOverflow = false;
    std::vector<TakeAutomationEvent> automation;
    std::vector<TakeRoutingEvent> routingAutomation;
    RackPlayback lastPlayback;
    double lastTempo = defaultTempo;
    bool lastBypass = false, routingOverflow = false;
    // The asset loader owns the descriptors. Audio only records their published numeric indices.
    struct AssetStamp { int frame; unsigned revision; };
    std::vector<AssetStamp> assetStamps;
    std::array<unsigned, takeAssetSlots.size()> observedAssets {};
    std::array<std::atomic<unsigned>, takeAssetSlots.size()> publishedAssets {};
    std::mutex assetAutomationMutex;
    std::vector<TakeAssetEvent> assetDescriptors;
    bool assetAutomationEnabled = false, assetOverflow = false;
    Values lastPrimary {}, lastDuplicates {};
    bool captureAutomation = false, automationInitialized = false, automationOverflow = false;
    double countInTempo = defaultTempo, framesPerBeat = 0.0;
    int countInBeats = 0, countInFrames = 0, remainingCountInFrames = 0;
    unsigned takeFormat = 0;
    int rawChannels = 0, processedChannels = 0;
    bool recordPracticeMix = false, recordBackingTrack = false, recordMicrophone = false;
    bool recordDry = true, recordProcessed = true;
    bool recordInputGainDI = false;
    int captureOffset = 0;
    int firstStart = 0, firstCount = 0, secondStart = 0, secondCount = 0;
    mutable std::mutex resultMutex;
    std::optional<Take> lastTake;
    juce::String lastNotice;
};
} // namespace cyfrin
