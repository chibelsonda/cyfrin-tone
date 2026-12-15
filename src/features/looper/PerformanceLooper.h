#pragma once

#include "core/audio/Tempo.h"
#include "core/dsp/DspPrimitives.h"
#include "core/realtime/RealtimeSnapshot.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

namespace cyfrin
{
/**
 * @brief Implements the standalone performance loop and one-step overdub undo.
 *
 * The callback owns the transport and page maps. User commands are queued,
 * and export copies a stable recording on a worker. Loop storage is allocated
 * during device setup.
 */
class PerformanceLooper final
{
public:
    static constexpr int maximumSeconds = 30;
    static constexpr float minimumLevel = -60.0f, maximumLevel = 0.0f;
    /// Loop transport states published to the control side.
    enum class State { unavailable, empty, recording, playing, overdubbing, stopped };
    /// Commands accepted by the callback at a transport boundary.
    enum class Command { none, record, play, overdub, undo, redo, stop, clear, advance };
    static_assert(std::atomic<Command>::is_always_lock_free);
    static_assert(std::atomic<float>::is_always_lock_free);
    static_assert(std::atomic<bool>::is_always_lock_free);

    /// Published transport snapshot. Positions and lengths are in sample frames and sample rate is in Hz.
    struct Status
    {
        State state = State::unavailable;
        double sampleRate = 0.0;
        int length = 0, position = 0, capacity = 0;
        bool canUndo = false, canRedo = false;
        int recordingLimit = 0, queuedEnd = 0;
        int capturedBars = 0;
        double playbackSpeed = 1.0;
    };

    /// Worker-owned copy of a stable loop and its sample rate in Hz.
    struct Recording
    {
        double sampleRate = 0.0;
        std::vector<Stereo> frames;
    };

    // Called during device setup or teardown, serialized with process().
    /// Allocate the loop at the new sample rate in Hz outside the callback.
    void prepare(double sampleRate) noexcept;
    /// Release storage when rendering has stopped.
    void release() noexcept;
    // Transport requests and status reads are serialized by the message thread.
    /// Queue a transport command from the message thread. Return whether a pending command could be accepted.
    bool request(Command command) noexcept;
    Status status() noexcept { return displayed.read(); }
    void setLevel(float decibels) noexcept;
    float level() const noexcept { return levelDb.load(std::memory_order_relaxed); }
    void setBarQuantization(bool enabled) noexcept { quantizeBars.store(enabled, std::memory_order_relaxed); }
    bool barQuantization() const noexcept { return quantizeBars.load(std::memory_order_relaxed); }
    void setTempoSync(bool enabled) noexcept { syncTempo.store(enabled, std::memory_order_relaxed); }
    bool tempoSync() const noexcept { return syncTempo.load(std::memory_order_relaxed); }
    // Copy a complete loop on a worker while playback continues. An empty result means no stable loop is available.
    /// Copy the active loop while playback continues. An empty recording means no stable loop was available.
    Recording copyRecording();
    // Capture the rig output before adding the loop. A null right channel means mono.
    /// Capture the rig before mixing the loop into the monitor. A null right channel means mono and BPM is measured in beats per minute.
    bool process(float* left, float* right, int frames, bool monitor = true, double bpm = defaultTempo,
                 Command timedCommand = Command::none) noexcept;

private:
    static constexpr int pageFrames = 512;
    using Frame = std::array<float, 2>;
    using Page = std::array<std::array<Frame, pageFrames>, 2>;
    enum class OverdubHistory { none, applied, undone };
    enum class StorageUse { idle, editing, copying };
    static_assert(std::atomic<StorageUse>::is_always_lock_free);

    bool editing() const noexcept;
    /// Resolve the timed or queued action and acquire edit access when needed.
    Command receiveCommand(bool& holdsStorage, Command timedCommand) noexcept;
    Command advanceCommand() const noexcept;
    // Returns true when Undo or Redo switches the active version of the loop.
    bool apply(Command command, double bpm) noexcept;
    void record(double bpm) noexcept;
    /// Translate a bar boundary to an absolute loop length in samples.
    int barEnd(int bars) const noexcept;
    void stop() noexcept;
    void play() noexcept;
    void publish() noexcept;
    float playbackGain() const noexcept;
    /// Calculate the playback-rate ratio for the current tempo when tempo sync is active.
    double speedAtTempo(double bpm) const noexcept;
    Frame playbackFrame(const std::vector<std::uint8_t>& banks) const noexcept;
    /// Return the writable frame from the active edit version and copy its page on first modification.
    Frame& editFrame(int sample) noexcept;

    std::vector<Page> pages;
    // Undo and Redo exchange these maps. Only pages touched by an overdub are copied.
    std::vector<std::uint8_t> activeBanks, alternateBanks;
    // Device setup and export can wait for each other. The audio thread uses only the storage flag.
    std::mutex storageSetup;
    std::atomic<StorageUse> storageUse { StorageUse::idle };
    double sampleRate = 0.0;
    double framesPerBar = 0.0, cursor = 0.0, speed = 1.0;
    int capacity = 0, length = 0, fade = 0, capturedBars = 0;
    int recordingLimit = 0, queuedEnd = 0;
    OverdubHistory history = OverdubHistory::none;
    State state = State::unavailable;
    std::atomic<Command> requested { Command::none };
    std::atomic<float> levelDb { maximumLevel };
    std::atomic<bool> quantizeBars { false }, syncTempo { false };
    Smoother loopGain;
    RealtimeSnapshot<Status> displayed;
};
} // namespace cyfrin
