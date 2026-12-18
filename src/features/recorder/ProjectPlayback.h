#pragma once

#include "core/realtime/RealtimeSnapshot.h"
#include "features/recorder/ProjectMasterEffects.h"
#include "features/recorder/RecordingProject.h"

#include <atomic>
#include <cstdint>
#include <thread>

namespace cyfrin
{
class Metronome;
class PreparedRecordingRig;

/// Standalone disk read-ahead and sample-clocked project mixer at the device sample rate.
class ProjectPlayback final
{
public:
    /// Playback is independent or advances only for frames accepted by the take writer.
    enum class Mode { stopped, audition, overdub };
    /// Outcome of one audio-thread addition to the monitor bus.
    enum class Mix { inactive, rendered, buffering, exhausted, interrupted };

    /// Callback-local monitor routing. A departing route stays active while its faders return to the rig.
    struct InputMonitorBlock
    {
        bool routed = false;
        int rigInput = -1;
        int secondRigInput = -1;
    };

    /// Post-fader stereo peaks and RMS in linear amplitude, with a latched full-scale peak indicator.
    struct Meter
    {
        std::array<float, 2> peak {}, rms {};
        bool clipped = false;
        float cuePeak = 0.0f; // Pre-fader headphone send peak across both playback legs.
        float hallPeak = 0.0f; // Post-fader send, linear peak across both channels.
        float gainReductionDb = 0.0f; // Reported for the arrangement master limiter.
    };

    /// A complete meter update for the tracks and the arrangement master bus.
    struct Meters
    {
        std::array<Meter, ProjectMixSettings::maximumTracks> tracks {};
        Meter master;
    };

    ProjectPlayback();
    ~ProjectPlayback();

    /// Cue an already mixed stereo source at a project sample position. Call outside the audio callback.
    void cue(std::unique_ptr<juce::AudioFormatReader> source, std::int64_t frame, std::optional<ProjectLoop> region = {});
    /// Cue separate pre-fader tracks in the layout returned by openProjectTracks(). Call on the message thread.
    void cueTracks(std::unique_ptr<juce::AudioFormatReader> source, const ProjectMixSettings& mixer, std::int64_t frame,
                   std::optional<ProjectLoop> region = {});
    /// Publish validated mixer controls without replacing the buffered audio or moving the transport.
    void setMixerSettings(const ProjectMixSettings& settings) noexcept;
    /// Publish the armed envelope position from the editor, or a negative value on release.
    void setTouch(float value) noexcept { touchPosition.store(value, std::memory_order_relaxed); }
    /// Allocate scratch for hardware inputs and initialize monitor ramps with the callback stopped.
    void prepareInputMonitor(double rate, int maximumBlockSize);
    /// Device lifecycle only. Reopening any device disarms independent headphone routing.
    void setCueAvailable(bool available) noexcept { cueState.store(available ? Cue::off : Cue::unavailable); }
    bool cueAvailable() const noexcept { return cueState.load() != Cue::unavailable; }
    bool cueEnabled() const noexcept { return cueState.load() == Cue::enabled; }
    /// Opt into the second output pair for this session. An unavailable pair cannot be armed.
    void setCueEnabled(bool enabled) noexcept;
    /// Publish the armed lanes' monitor gains from the message thread. A default mix restores normal rig monitoring.
    void setInputMonitor(const ProjectInputMonitorMix& mix) noexcept;
    /// Publish a worker-prepared rig from the message thread and retire the previous context off the callback.
    void setSecondaryRig(std::shared_ptr<PreparedRecordingRig> rig);
    /// Render the second armed input outside active capture, returning borrowed callback scratch.
    const juce::AudioBuffer<float>* renderIdleSecondary(const juce::AudioBuffer<float>& input, int channel) noexcept;
    /// Adopt monitor settings and preserve enabled raw inputs before the callback processes the rig in place.
    /// @param input Callback buffer containing raw inputs at the first @p channels indices.
    /// @param channels Number of enabled hardware input channels.
    /// @param bypass Bypass the project monitor when the legacy Practice mix has its own capture tap.
    /// @return The monitor route for this callback, including the assigned mono rig input or -1 for normal rig monitoring.
    InputMonitorBlock stageInputMonitor(const juce::AudioBuffer<float>& input, int channels, bool bypass) noexcept;
    /// Route the post-rig monitor output after the recording taps. Uses only prepared scratch and 10 ms ramps.
    /// @param output Callback buffer containing the rendered rig.
    /// @param stereo Whether the main output has two channels.
    /// @param second Optional processed secondary input, borrowed for this callback only.
    /// @param leadIn Click-only frames preceding the project position in this block.
    /// @param cue Optional cleared stereo device pair for armed pre-fader sends, borrowed for this block.
    /// @return Whether the project monitor changed the callback buffer.
    bool mixInputMonitor(juce::AudioBuffer<float>& output, bool stereo, const juce::AudioBuffer<float>* second = nullptr,
                         int leadIn = 0, juce::AudioBuffer<float>* cue = nullptr) noexcept;
    /// Fold the complete stereo monitor to (L+R)/2 after all capture taps on the callback.
    /// The side component fades over 10 ms. Master meters and offline exports retain full stereo.
    void applyMonitorWidth(juce::AudioBuffer<float>& output) noexcept;
    /// Read meters from the single message-thread consumer. The master excludes the live guitar and count-in.
    Meters readMeters() noexcept;
    /// Activate a cued stream once its initial block is buffered.
    bool start(Mode requested) noexcept;
    /// Stop consuming samples. The buffered stream is released on cue replacement or destruction.
    void stop() noexcept;
    Mode mode() const noexcept { return playback.load(); }
    std::int64_t position() const noexcept { return playhead.load(std::memory_order_relaxed); }
    /// Exclusive source end for this cue, which may be shorter than the full arrangement.
    std::int64_t sourceEnd() const noexcept { return endFrame.load(std::memory_order_relaxed); }
    bool ready() const noexcept;
    bool failed() const noexcept;
    /// Report an audition waiting for read-ahead while retaining its sample position.
    bool isBuffering() const noexcept;

    /// Add the monitor mix on the audio thread without waiting. Audition underruns refill at the current sample.
    /// An overdub underrun or permanent read error interrupts playback so only aligned captures are committed.
    /// A non-looping audition holds the playhead at the end during one Hall decay interval.
    /// @param click Optional monitor-only click that follows the same sample positions as the arrangement.
    /// @param cue Optional stereo headphones at the same offset and length. Receives pre-fader sends and the click.
    Mix mix(juce::AudioBuffer<float>& output, int offset, int frames, Mode requested, Metronome* click = nullptr,
            juce::AudioBuffer<float>* cue = nullptr) noexcept;

private:
    enum class Fill { active, complete, failed };
    /// Smoothers owned by the audio callback after cueing. Coefficients interpolate over 10 ms.
    struct TrackFaders
    {
        void prepare(double rate, const ProjectTrackGains& gains) noexcept;
        void setTarget(const ProjectTrackGains& gains) noexcept;
        void sum(const float* mono, const float* stereoLeft, const float* stereoRight, float* left, float* right,
                 int count, Meter& levels, ProjectRouting& routing, std::size_t lane, std::int64_t frame) noexcept;

        /// Add centered mono and preserved stereo to the cue before channel processing and measure both legs.
        void sendCue(const juce::AudioBuffer<float>& sources, int channel, int source, juce::AudioBuffer<float>& output,
                     int offset, int count, Meter& levels) noexcept;
        juce::LinearSmoothedValue<float> monoLeft, monoRight, stereoLeft, stereoRight, cueGain;
    };

    /// Install a queue and reader after the preceding consumer and worker have stopped.
    void cueSource(std::unique_ptr<juce::AudioFormatReader> source, const ProjectMixSettings* mixer,
                   std::int64_t frame, std::optional<ProjectLoop> region);
    /// Mix queued audio followed by the remaining wet tail. Meter holds cover the entire callback.
    void mixTracks(juce::AudioBuffer<float>& output, int offset, int first, int firstCount, int second, int secondCount,
                   int blockFrames, juce::AudioBuffer<float>* cue) noexcept;
    /// Mix one contiguous span on the project clock, splitting at loop boundaries.
    void sumTracks(float* left, float* right, int source, int frames, Meters& meter, std::int64_t frame) noexcept;
    /// Prime routing and master history before publishing any samples, then decode until stopped or drained.
    void read(std::unique_ptr<juce::AudioFormatReader> source, std::int64_t frame);
    /// Stop the worker and wait for any callback that was using the old queue before resetting it.
    void reset();

    /// Device preparation and the message thread update this switch. It is never saved in a project.
    enum class Cue { unavailable, off, enabled };
    std::atomic<Cue> cueState { Cue::unavailable };
    RealtimeSnapshot<ProjectInputMonitorMix> inputMonitorTarget;
    std::array<std::array<juce::LinearSmoothedValue<float>, 2>, ProjectInputMonitorMix::sourceCount> inputMonitorGains, inputCueGains;
    juce::AudioBuffer<float> rawMonitorInputs;
    juce::AudioBuffer<float> idleSecondaryOutput;
    std::shared_ptr<PreparedRecordingRig> secondaryOwner; // Message-thread ownership.
    std::atomic<PreparedRecordingRig*> publishedSecondary { nullptr }, borrowedSecondary { nullptr };
    int inputMonitorRate = 0; // Set before starting the callback.
    std::array<bool, maximumRecorderInputs> rawMonitorReady {};
    juce::LinearSmoothedValue<float> monitorWidth { 1.0f };
    ProjectInputMonitorMix stagedMonitor; // Audio-thread snapshot shared by staging and post-capture mixing.
    bool inputMonitorRouted = false;

    static constexpr int queueFrames = 65536, readAheadFrames = 16384, mixFrames = ProjectRouting::capacity;
    int trackCount = 0, clipHoldFrames = 0;
    int tailFrames = 0; // Set at cue time, consumed by the callback only after the last source frame.
    double sampleRate = 48000.0, projectTempo = 120.0;
    MusicalMeter projectMeter;
    std::vector<ProjectTempo> tempoChanges; // Immutable between cue and callback retirement.
    /// Split the monitor click at downbeats of the prepared map. The caller handles loop wraps.
    void mixClick(Metronome& click, juce::AudioBuffer<float>& output, int offset, int frames,
                  std::int64_t frame, bool countIn) const noexcept;
    bool mixingTracks = false;
    RealtimeSnapshot<ProjectMixGains> gainsTarget;
    RealtimeSnapshot<Meters> meterOutput;
    std::atomic<bool> meterReady { false };
    std::array<TrackFaders, ProjectMixSettings::maximumTracks> trackFaders;
    juce::LinearSmoothedValue<float> masterGain { 1.0f };
    ProjectMasterEffects masterEffects;
    ProjectRouting routing;
    std::atomic<float> touchPosition { -1 };
    std::array<int, ProjectMixSettings::maximumTracks + 1> clipHold {};
    std::array<std::array<float, 2>, ProjectMixSettings::maximumTracks + 1> meterPeaks {};
    std::array<std::array<float, 4>, ProjectMixSettings::maximumTracks + 1> peakEnvelope {}; // L, R, Hall, cue
    std::array<std::array<float, mixFrames>, 2> bus {};
    juce::AbstractFifo fifo { queueFrames };
    juce::AudioBuffer<float> samples { 2, queueFrames };
    std::thread worker;
    std::atomic<bool> decoding { false }, consuming { false };
    std::atomic<bool> buffering { false };
    std::atomic<Fill> fill { Fill::complete };
    std::atomic<Mode> playback { Mode::stopped };
    std::atomic<std::int64_t> playhead { 0 }, endFrame { 0 };
    std::optional<ProjectLoop> loop; // Published with the mode after cueing and reset after callback acknowledgement.
};
} // namespace cyfrin
