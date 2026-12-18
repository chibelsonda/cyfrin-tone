#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>

#include "infrastructure/devices/LoopingFileSource.h"
#include "infrastructure/devices/PitchPreservingSource.h"

namespace cyfrin
{
// Owns a read-ahead stream. File and transport changes are serialized off the audio thread.
/// Owns the backing or take transport and its read-ahead worker. Control calls replace sources and the audio callback renders the prepared transport.
class AudioFilePlayer final
{
public:
    /// Half-open playback region measured in seconds.
    struct LoopRegion { double start, end; };
    /// Playback speed, pitch settings, and looping behavior used when attaching a source.
    struct PlaybackSettings
    {
        float speed = 1.0f;
        std::int16_t semitones = 0;
        bool keepPitch = false;
    };
    /// Initial transport and playback settings for a newly loaded file.
    struct LoadSettings
    {
        PlaybackSettings playback;
        std::optional<LoopRegion> loop;
        double position = 0.0;
    };
    /// Distinguishes stopped, manual preview, and Recorder-controlled playback.
    enum class Playback { stopped, manual, recording };
    static constexpr double minimumLoopSeconds = 0.05;
    static constexpr float minimumSpeed = 0.5f, maximumSpeed = 1.5f;
    static constexpr int minimumTranspose = -12, maximumTranspose = 12;

    ~AudioFilePlayer();

    /// Prepare the transport for a maximum block size in frames and a sample rate in Hz.
    void prepare(int blockSize, double rate);
    /// Release transport resources for the previous device format.
    void release();
    /// Open a file and install its reader as the current source.
    juce::Result load(const juce::File& file);
    /// Open a supported audio file on the control side and return an owned reader if decoding is available.
    static std::unique_ptr<juce::AudioFormatReader> openReader(const juce::File& file);
    /// Take ownership of the decoded reader and apply any supplied initial transport settings.
    juce::Result load(std::unique_ptr<juce::AudioFormatReader> reader, std::optional<LoadSettings> initial = {});
    /// Validate the requested region in seconds or clear the active loop.
    juce::Result setLoop(std::optional<LoopRegion> region);
    /// Apply playback settings and rebuild the source chain when speed or pitch handling changes.
    juce::Result setPlaybackSettings(PlaybackSettings settings);
    /// Set optional manual A/B practice pauses (0–10 s) and a five-point speed increase every 1–16 passes.
    /// Zero passes disables progression. Reconfigure while stopped on the control thread.
    bool setRehearsal(int restSeconds, int passes);
    /// The practice controller schedules a source rebuild off the audio thread at this boundary.
    bool wantsFasterLoop() const noexcept { return speedDue.load(); }
    bool resting() const noexcept { return inRest.load(); }
    /// Start manual playback when a prepared source is available.
    bool play();
    /// Cue the backing source for Recorder-controlled playback and wait for read-ahead readiness.
    juce::Result cueForRecording();
    void pause() noexcept { playback.store(Playback::stopped); }
    /// Stop playback and seek back to the active region start.
    void stop();
    /// Set the playback position in seconds, constrained by the current source.
    void seek(double seconds);
    bool isPlaying(Playback mode = Playback::manual) const noexcept { return playback.load() == mode; }
    bool isPrepared() const noexcept { return prepared.load(); }
    double position() const noexcept { return playbackSeconds.load(std::memory_order_relaxed); }
    double duration() const noexcept { return durationSeconds.load(std::memory_order_relaxed); }
    PlaybackSettings playbackSettings() const noexcept { return settings.load(std::memory_order_relaxed); }

    // Replaces up to the requested number of frames while playing.
    /// Fill the requested frames for the selected transport mode. A busy outer control mutex causes the range to be cleared. JUCE's transport also uses internal synchronization.
    void render(juce::AudioBuffer<float>& output, int frames, Playback mode = Playback::manual);

private:
    /// Connect the selected playback processing chain at the requested position in seconds.
    void attachSource(PlaybackSettings settings, double position);
    /// Disconnect transport from the current source before rebuilding or releasing it.
    void detachSource();
    /// Check whether the read-ahead transport can supply audio for the current cue.
    bool readAheadReady();
    void rewindIfFinished();
    /// Seek while the caller holds the transport control mutex.
    void seekLocked(double seconds);

    /// Restart the rehearsal clock after a seek or source rebuild while holding the control mutex.
    void resetRehearsal(double position) noexcept;
    std::mutex control;
    int restSeconds = 0, stepEvery = 0, completed = 0, restFrames = 0;
    double loopFrames = 0, untilBoundary = 0; // Fractional device frames carry across repeats.
    std::atomic<bool> speedDue { false }, inRest { false };
    std::atomic<Playback> playback { Playback::stopped };
    std::atomic<bool> prepared { false };
    std::atomic<float> playbackSeconds { 0.0f }, durationSeconds { 0.0f };
    std::atomic<PlaybackSettings> settings { PlaybackSettings {} };
    int expectedBlockSize = 0;
    double deviceRate = 0.0;
    double transportRate = 0.0;
    double timelineScale = 1.0;
    juce::TimeSliceThread readAhead { "Studio audio read-ahead" };
    std::unique_ptr<LoopingFileSource> source;
    std::unique_ptr<PitchPreservingSource> stretched;
    std::unique_ptr<juce::BufferingAudioSource> buffered;
    juce::AudioTransportSource transport;
};
} // namespace cyfrin
