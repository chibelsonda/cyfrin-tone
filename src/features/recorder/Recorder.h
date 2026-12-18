#pragma once

#include "features/recorder/RecorderInputs.h"

#include "core/audio/Tempo.h"
#include "core/audio/RigInputTap.h"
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
class PreparedRecordingRig;
/**
 * @brief Captures aligned stems and the starting rig for standalone takes.
 *
 * Transport commands run on the message thread. The audio producer reserves
 * sample ranges in a preallocated FIFO. A disk writer drains it, checkpoints
 * WAV headers, and manages camera and export work.
 */
class Recorder final
{
public:
    /// Maximum capture duration per take, independent of the project timeline.
    static constexpr int maximumMinutes = 30;
    static constexpr unsigned routeStemCount = PathGraph::maxPaths + PathGraph::maxGroups;

    /// Recorder transport and file writer states, including recoverable stop reasons.
    enum class State { idle, opening, countingIn, preRolling, recording, paused, stopping, limit, punchComplete, overrun, playbackInterrupted, lowStorage, deviceChanged,
                       exportingVideo, saved, failed };

    /// Disk worker progress during a stop. The transport state retains the reason for stopping.
    enum class SaveStage { draining, stoppingCamera, syncing, checking, publishing, metadata };

    /// Starting snapshot of take options and the optional backing-track cue operation.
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
        int monoDryInput = -1; // Enabled input index, or -1 for the existing DI channel layout.
        int minimumInputs = 1; // Required enabled hardware inputs at capture start.
        std::optional<RecorderInputRange> projectInput; // Overrides the legacy DI channel layout for an arrangement take.
        std::vector<RecorderInputRange> additionalInputs; // Additional arrangement stems in journal order.
        int secondRigStem = -1; // Index in additionalInputs when the second rig is configured.
        std::optional<bool> saveSecondDry; // Inherits saveDry when no separate mode is supplied.
        std::shared_ptr<PreparedRecordingRig> secondRig;
        juce::MemoryBlock secondRigState;
        // Align both processed WAVs at capture. The caller must use zero wet offsets in the project journal.
        bool alignProcessed = false;
        bool projectOverdub = false;
        int projectFrameLimit = 0; // Zero uses the normal Recorder duration limit.
        int projectPreRollFrames = 0; // Device frames to play before a bounded overdub, in place of a count-in.
        MusicalMeter countInMeter; // Denominator beats used by the count-in clock.
        unsigned routeStems = 0; // PathGraph recording mask for an aligned processed take.
        juce::String projectJournal; // Placement metadata written before opening the project WAVs.
    };

    /// Audio callback handoff describing the part of a device block included in the take.
    struct Block
    {
        int countInFrames = 0;
        int projectPreRollFrames = 0; // Playback-only frames at the start of this buffer.
        int linkedFrames = 0;
        bool startsCountIn = false;
        double countInTempo = defaultTempo;
        MusicalMeter countInMeter;
        bool capturesPracticeMix = false;
        bool capturesBackingTrack = false;
        int projectRigInput = -1; // Enabled device slot for a mono project rig, or -1 for the ordinary rig layout.
        int projectFrames = 0; // Accepted capture frames to advance the arrangement in this callback.
        bool drainsProject = false; // Call endProjectBlock after monitoring without advancing transport.
        int secondRigInput = -1; // Assigned secondary rig input for the current callback.
    };

    /// Saved recording identity, sample count, sample rate in Hz, and available stems.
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
        juce::String label {}; // Optional library display name; audio and take paths retain their identity.
        std::array<bool, maximumRecorderInputs - 1> additionalInputs {}; // Available arrangement stems in journal order.
        bool hasSecondRig = false;

        /// Exclusive ends in take frames when a device stop prevented either rig from draining.
        /// Equal-length WAVs retain the complete DI. Placement must exclude padded wet suffixes.
        struct RigFrames
        {
            std::int64_t primary = 0, secondary = 0;
        };
        std::optional<RigFrames> rigFrames {};
        unsigned routeStems = 0; // Successfully published or recovered stereo taps.
        /// Stable names are shared by the writer, project journal, recovery and portable export.
        juce::File routeFile(unsigned port, bool checkpoint = false) const;

        /// Return the project placement journal beside the original checkpoint WAVs.
        juce::File projectJournalFile() const { return folder.getChildFile("Project Recording.json"); }
        /// Return a numbered arrangement input stem. The zero-based slot matches the recording journal.
        juce::File additionalInputFile(int slot, bool checkpoint = false) const;
        juce::File dryFile() const { return folder.getChildFile("Dry DI.wav"); }
        juce::File wetFile() const { return folder.getChildFile("Processed.wav"); }
        /// Return the independent second processed stem or its recoverable WAV checkpoint.
        juce::File secondRigFile(bool checkpoint = false) const
        {
            return folder.getChildFile(checkpoint ? "Second Processed.partial.wav" : "Second Processed.wav");
        }
        /// Return the archived configuration that produced the second processed stem.
        juce::File secondRigSnapshot() const { return folder.getChildFile("Second Rig.ct"); }
        juce::File practiceMixFile() const { return folder.getChildFile("Practice Mix.wav"); }
        juce::File backingFile() const { return folder.getChildFile("Backing Track.wav"); }
        juce::File microphoneFile() const { return folder.getChildFile("Microphone.wav"); }
        juce::File cameraMicrophoneFile() const { return folder.getChildFile("Camera Microphone.wav"); }
        juce::File inputGainFile() const { return folder.getChildFile("Input Gain DI.wav"); }
        juce::File rigFile() const;
        juce::File rigFileForSave() const;
        juce::File mixerFile() const { return folder.getChildFile("Mixer.json"); }
        juce::File automationFile() const { return folder.getChildFile("Rig Automation.json"); }
        juce::File videoFile() const { return folder.getChildFile("Performance.mp4"); }
        double seconds() const noexcept { return static_cast<double>(frames) / sampleRate; }
        juce::String displayName() const { return label.isNotEmpty() ? label : folder.getFileName(); }
    };

    Recorder() = default;
    ~Recorder();

    /// Publish the new capture sample rate in Hz and input and output channel counts.
    void prepare(double rate, int dryChannels, int wetChannels) noexcept;
    /// End affected capture and revoke the current idea buffer when the device or format changes.
    void deviceStopped() noexcept;
    bool start(const juce::File& parent) { return start(parent, {}); }
    /// Queue creation of a take under the parent directory. Return whether the request was accepted, before file creation completes.
    /// Project takes reuse unused trailing channel storage for two to four seconds of queue capacity
    /// at supported rates. This absorbs temporary writer delays without delaying live monitoring.
    /// @note Call off the audio thread. Starting a take discards the idea ring and can join the previous writer
    /// and resize the capture FIFO.
    bool start(const juce::File& parent, StartOptions options);
    /// Pause or resume capture. The video timeline maps the resulting spans to contiguous WAV sample frames.
    void togglePause() noexcept;
    /// Request a writer stop and finalize queued audio asynchronously.
    void stop() noexcept;
    /// Release the audio callback's project span after playback. Commit captured samples only when playback succeeds.
    /// During post-roll this releases the secondary monitor buffer without advancing project playback.
    /// @param playbackReady Whether the arrangement rendered the entire pre-roll and capture span.
    void endProjectBlock(bool playbackReady) noexcept;
    /// Queue MP4 recovery from existing source footage and the take timeline.
    bool retryVideoExport(const Take& take);
    /// Queue extraction of a missing camera microphone WAV from the retained capture.
    bool retryCameraMicrophone(const Take& take);
    /// Build a new soundtrack from the chosen reamp and optional stem gains in dB while reusing the take's picture.
    bool exportReampedVideo(const Take& take, const juce::File& reamp, std::optional<float> backingLevelDb = {},
                             std::optional<float> microphoneLevelDb = {}, std::optional<float> cameraMicLevelDb = {});
    /// Queue a delivery encode to the specified destination with the supplied edit and encoding settings.
    bool deliverVideo(const Take& take, const juce::File& destination, VideoDelivery settings);
    /// Signal the active export worker to cancel and discard its unfinished output.
    void cancelVideoExport() noexcept;
    bool isCancelingVideoExport() const noexcept { return exportCanceled.load(std::memory_order_relaxed); }
    float videoExportProgress() const noexcept { return exportProgress.load(std::memory_order_relaxed); }
    State state() const noexcept { return status.load(); }
    bool ready() const noexcept { return deviceFormat.load() != 0; }

    /// Mono ring for one explicit input. The audio producer owns the cursors until detach on the message thread.
    struct Idea
    {
        juce::String project;
        int channel = 0, rate = 0, next = 0, frames = 0;
        std::vector<float> samples;
        /// Write chronological 32-bit float DI to a fresh project take folder on a file worker.
        juce::Result write(const juce::File& directory, Take& take) const;
    };

    /// Allocate up to 30 seconds on explicit message-thread opt-in. Previous contents are discarded.
    bool enableIdea(const juce::String& projectId, int input, int rate);
    /// Stop retention and detach the last phrase for the same project. Pass an empty ID to discard.
    std::unique_ptr<Idea> detachIdea(const juce::String& projectId = {});
    /// Selected zero-based input on the message thread, or -1 while disabled.
    int ideaInput() const noexcept { return (ideaEpoch.load() & 1u) && idea ? idea->channel : -1; }
    /// Copy the opted-in raw channel before DSP on the standalone audio thread. No disk access or allocation.
    void retainIdea(const juce::AudioBuffer<float>& input) noexcept;
    /// Report the number of enabled standalone input channels.
    int inputChannels() const noexcept { return static_cast<int>(deviceFormat.load(std::memory_order_relaxed) & inputMask); }
    /// Current mono or stereo processed WAV layout. Zero when the device is closed.
    int rigOutputChannels() const noexcept { return static_cast<int>((deviceFormat.load(std::memory_order_relaxed) >> inputBits) & 3u); }
    bool canUseMicrophone() const noexcept { return inputChannels() >= 2; }
    void setMicrophoneInputEnabled(bool enabled) noexcept { microphoneInput.store(enabled, std::memory_order_relaxed); }
    bool isMicrophoneInputEnabled() const noexcept { return microphoneInput.load(std::memory_order_relaxed) && canUseMicrophone(); }
    bool isRecordingWithBacking() const noexcept { return busy(state()) && linkedBacking.load(); }
    bool isCapturingVideo() const noexcept
    {
        return videoActive.load(std::memory_order_relaxed) && !videoLost.load(std::memory_order_relaxed);
    }
    /// Query the target volume on a file worker. Distinguish a full volume (zero) from unknown space (-1).
    static juce::int64 recordingSpace(const juce::File& directory);
    /// Whole minutes of WAV payload after a 16 MiB reserve, or -1 for unknown space or invalid format.
    /// Include every stored channel once. This estimates capacity independently of the per-take limit.
    static int estimateDiskMinutes(juce::int64 freeBytes, int rate, int bits, int channels) noexcept;
    /// Whole minutes available on the target volume after reserve. Negative means unknown.
    int diskMinutesRemaining() const noexcept { return diskMinutes.load(std::memory_order_relaxed); }
    /// Sample the published backlog between input blocks while the queue size is fixed.
    /// Excludes processed samples still waiting for DSP latency compensation.
    int queuedWriteFrames() const noexcept { return fifo.getNumReady(); }
    int countInBeatsRemaining() const noexcept { return remainingBeats.load(std::memory_order_relaxed); }
    static bool busy(State state) noexcept;
    /// Return whether a manual or automatic stop is draining the writer and finalizing the take.
    static bool finalizingTake(State state) noexcept;
    /// Sample while finalizingTake(state()) is true. Short steps can pass between UI polls.
    SaveStage saveStage() const noexcept { return saving.load(std::memory_order_relaxed); }
    /// Short transport label for the worker operation observed by the message thread.
    static const char* saveStageText(SaveStage) noexcept;
    /// Return the current take length expressed in seconds.
    double elapsedSeconds() const noexcept;
    void copyWaveformTo(RecordingWaveform::Preview& destination) const { waveform.copyTo(destination); }
    /// Copy the latest finalized take when one is available.
    std::optional<Take> latestTake() const;
    /// Copy the latest transport or file error message for display.
    juce::String notice() const;

    /** Audio callback only. Capture the pre-rig input and reserve the block for later taps.
     *  A full FIFO rejects the entire new input span. If earlier inputs still need delayed output,
     *  process the rig and honor drainsProject on this same callback even with zero projectFrames.
     *  @return Lead-in boundaries and flags used by the caller to route arrangement, backing, and monitor taps.
     */
    Block beginBlock(const juce::AudioBuffer<float>& buffer) noexcept;
    /// Render and capture the second rig before the primary rig overwrites hardware input samples.
    const juce::AudioBuffer<float>* renderSecondRig(const juce::AudioBuffer<float>& input, const Block& block) noexcept;
    /// Borrow the post-gain spans and output delay trace until endBlock. Pass this to Engine::processRack
    /// on every callback, including the final callbacks that drain the rig after a stop.
    RigInputTap inputGainTap() noexcept;
    /// Store changed controls, routing, and preset tail decisions at the current captured frame.
    void captureRigAutomation(const Values& primary, const Values& duplicates, const RackPlayback& playback,
                              double tempo, bool bypass) noexcept;
    /// Queue a control-side asset change and its A2 preference for the take timeline. May lock and inspect the file.
    void noteRigAsset(Slot slot, const juce::File& source, CabinetVoicing cabinet, NamA2Size size = NamA2Size::standard);
    /// Copy processed frames, including any delayed output following a punch or stop.
    /// Monitor and project taps can extend the lifetime of the current FIFO reservation.
    void endBlock(const juce::AudioBuffer<float>& buffer) noexcept;
    /// Copy the backing track region into an active capture reservation.
    void copyBacking(const juce::AudioBuffer<float>& buffer, int offset, int frames) noexcept;
    // Finish after backing playback and before the click.
    /// Copy the practice mix after the monitor stage and commit the current capture reservation.
    void endMonitorBlock(const juce::AudioBuffer<float>& buffer) noexcept;

private:
    static constexpr int minimumFifoFrames = 65536;
    static constexpr int processedChannel = 2, practiceMixChannel = 4, practiceMixChannels = 2;
    static constexpr int backingChannel = 6, backingChannels = 2;
    static constexpr int microphoneChannel = 8;
    static constexpr int inputGainChannel = 9;
    static constexpr int additionalInputChannel = inputGainChannel + 2;
    static constexpr int secondRigChannel = additionalInputChannel + maximumRecorderInputs - 1;
    static constexpr unsigned inputBits = 5, inputMask = (1u << inputBits) - 1u, rateShift = inputBits + 2;
    static constexpr int maximumCountInBeats = 4 * MusicalMeter::maximumBeatsPerBar;
    int dryInputOffset = 0, requiredInputs = 0;
    int projectRigInput = -1;
    std::vector<RecorderInputRange> additionalInputs; // Immutable from the first writer state through the last callback.
    int secondRigStem = -1;
    bool recordSecondDry = true; // Frozen before starting the file writer.
    std::shared_ptr<PreparedRecordingRig> secondRig;
    bool projectOverdub = false;
    int projectFrameLimit = 0;
    static bool processesAudio(State state) noexcept
    {
        return state == State::countingIn || state == State::preRolling || state == State::recording;
    }
    static bool accepting(State state) noexcept;
    /// Publish the stop reason and wake the writer to drain the queue.
    void requestStop(State reason) noexcept;
    /// Publish placement metadata before opening audio. The worker checkpoints the first
    /// completed write and targets 250 ms between later updates while capturing. On interrupted
    /// drain, journal the confirmed rig ranges before exposing padded samples to recovery.
    /// Publish progress separately from stop reasons. No save step runs on the audio callback.
    void saveTake(juce::File parent, const std::optional<VideoOptions>& video,
                  const juce::MemoryBlock& rigState, int bitsPerSample, const juce::String& mixerState, const juce::String& projectJournal,
                  const juce::MemoryBlock& secondRigState);
    /// Start an offline export only when Recorder can take ownership of another worker job.
    bool startSavedVideoExport(std::function<juce::Result()> job, juce::String outputName);
    /// Build cancellation and progress callbacks tied to the Recorder export state.
    ExportControl videoExportControl();
    /// Export the completed take from retained camera footage and the selected audio stem.
    juce::Result exportVideo(const Take& take);
    void complete(State finalState, juce::String message, std::optional<Take> take = {});
    void copy(const juce::AudioBuffer<float>& buffer, int firstChannel, int channels, int inputChannel = 0) noexcept;
    /// Audio-thread cursor into the reserved, unpublished portion of the input FIFO.
    struct WetCursor
    {
        int ready = 0;
    };
    /// Match rig output to accepted input timestamps. Dropped timeline positions during a route
    /// transition use the dry input, matching the engine's bypass during route warmup.
    void alignWet(const juce::AudioBuffer<float>& output, WetCursor& cursor, int destination,
                  int channels, int dry, int fixedDelay = -1) noexcept;
    /// Publish only the prefix that has arrived from every rig. Count input frames independently.
    void commitBlock() noexcept;
    /// Map the current captured audio block to the monotonic camera clock.
    void stampVideoBlock(int bufferFrames, int offset, int frames, unsigned revision) noexcept;

    /// Capture storage is fixed from publication through writer completion. A second rig's
    /// stereo slots are addressable only when secondRigStem is nonnegative.
    juce::AudioBuffer<float> samples;
    juce::AbstractFifo fifo { minimumFifoFrames };
    // The producer owns unpublished frames until drainOpen is closed and copying is false.
    // The worker can then finalize the pending DI after a lost device or callback timeout.
    bool alignProcessed = false, draining = false, bridgedTransition = false;
    std::atomic<bool> drainOpen { false }, awaitingWet { false };
    int pendingStart = 0, pendingFrames = 0, callbackFrames = 0, secondDryChannel = 0;
    std::int64_t callbackClock = 0;
    std::vector<std::int64_t> inputTimes;
    std::vector<int> outputDelays;
    WetCursor primaryWet, secondaryWet;
    // Fixed tap indices map sparse graph ports to dense stereo pairs in the existing take FIFO.
    std::array<RigInputTap::Span, routeStemCount> routeTaps {};
    std::vector<unsigned> armedPorts;
    juce::AudioBuffer<float> routeScratch;
    int firstRouteChannel = 0;
    RecordingWaveform waveform;
    std::thread writer;
    std::atomic<State> status { State::idle };
    std::atomic<SaveStage> saving { SaveStage::draining };
    std::atomic<unsigned> deviceFormat { 0 };
    // Odd epochs permit capture. A fresh epoch prevents a delayed callback borrowing a replacement ring.
    std::atomic<unsigned> ideaEpoch { 0 };
    std::atomic<bool> copyingIdea { false };
    std::unique_ptr<Idea> idea;
    std::atomic<int> takeRate { 0 };
    std::atomic<int> captured { 0 };
    // The second status check in beginBlock and this flag let the writer drain an in-flight block on stop.
    std::atomic<bool> copying { false };
    std::atomic<bool> linkedBacking { false };
    std::atomic<int> diskMinutes { -1 };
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
    MusicalMeter countInMeter;
    int countInBeats = 0, countInFrames = 0, remainingCountInFrames = 0;
    int remainingProjectPreRollFrames = 0; // Audio-thread countdown once the writer opens the take.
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
