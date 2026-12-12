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
class AudioFilePlayer final
{
public:
    struct LoopRegion { double start, end; };
    struct PlaybackSettings
    {
        float speed = 1.0f;
        std::int16_t semitones = 0;
        bool keepPitch = false;
    };
    struct LoadSettings
    {
        PlaybackSettings playback;
        std::optional<LoopRegion> loop;
        double position = 0.0;
    };
    enum class Playback { stopped, manual, recording };
    static constexpr double minimumLoopSeconds = 0.05;
    static constexpr float minimumSpeed = 0.5f, maximumSpeed = 1.5f;
    static constexpr int minimumTranspose = -12, maximumTranspose = 12;

    ~AudioFilePlayer();

    void prepare(int blockSize, double rate);
    void release();
    juce::Result load(const juce::File& file);
    static std::unique_ptr<juce::AudioFormatReader> openReader(const juce::File& file);
    juce::Result load(std::unique_ptr<juce::AudioFormatReader> reader, std::optional<LoadSettings> initial = {});
    juce::Result setLoop(std::optional<LoopRegion> region);
    juce::Result setPlaybackSettings(PlaybackSettings settings);
    bool play();
    juce::Result cueForRecording();
    void pause() noexcept { playback.store(Playback::stopped); }
    void stop();
    void seek(double seconds);
    bool isPlaying(Playback mode = Playback::manual) const noexcept { return playback.load() == mode; }
    bool isPrepared() const noexcept { return prepared.load(); }
    double position() const noexcept { return playbackSeconds.load(std::memory_order_relaxed); }
    double duration() const noexcept { return durationSeconds.load(std::memory_order_relaxed); }
    PlaybackSettings playbackSettings() const noexcept { return settings.load(std::memory_order_relaxed); }

    // Replaces up to the requested number of frames while playing.
    void render(juce::AudioBuffer<float>& output, int frames, Playback mode = Playback::manual);

private:
    void attachSource(PlaybackSettings settings, double position);
    void detachSource();
    bool readAheadReady();
    void rewindIfFinished();
    void seekLocked(double seconds);

    std::mutex control;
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
