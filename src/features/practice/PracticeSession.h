#pragma once

#include "features/practice/Metronome.h"
#include "features/effects/dynamics/Limiter.h"
#include "features/tuner/PitchTuner.h"
#include "infrastructure/devices/AudioFilePlayer.h"

#include <array>

namespace cyfrin
{
/**
 * @brief Owns the standalone backing track, metronome, tuner, and monitor mixer.
 *
 * Track and session operations use the worker. The callback mixes playback
 * with the already rendered rig and reads the published monitoring controls.
 */
class PracticeSession final
{
public:
    static constexpr float minimumMonitorLevel = -60.0f, maximumMonitorLevel = 0.0f;
    /// Selectable monitor mixer channel strips.
    enum class MixerChannel { guitar, backing, master, microphone };
    /// Strip level in dB, pan, mute, and solo settings.
    struct MixerSettings { float level, pan; bool mute, solo; };
    /// Latest peak and RMS monitor measurements in linear amplitude.
    struct MixerMeter { float peak, rms; };

    /// Backing loop endpoints in seconds and the current enable state.
    struct LoopSelection
    {
        std::optional<double> a, b;
        bool enabled = false;
    };

    /// Session information needed to relink a missing backing track.
    struct MissingBacking
    {
        juce::File sessionFile;
        juce::File trackFile;
    };

    /// Latest background practice operation message and related track information.
    struct ImportStatus
    {
        juce::File file;
        juce::String error;
        unsigned revision = 0;
        LoopSelection loop;
        juce::File sessionFile;
        juce::String notice;
        std::optional<MissingBacking> missingBacking;
    };

    /// Settings stored alongside the backing track reference in a practice session file.
    struct SessionSettings
    {
        juce::File backingTrack;
        LoopSelection loop;
        AudioFilePlayer::PlaybackSettings playback;
        double position = 0.0;
        float backingLevel = -12.0f, guitarLevel = 0.0f;
    };

    ~PracticeSession();
    /// Prepare the backing transport and mixer for the audio block size in frames and sample rate in Hz.
    void prepare(int blockSize, double rate);
    /// Release prepared device playback resources while audio is stopped.
    void release();
    /// Queue decoding and analysis of the selected backing track.
    bool importBackingTrack(const juce::File& file);
    /// Queue persistence of the current practice session settings.
    bool saveSession(const juce::File& file);
    /// Queue loading of a saved session and its backing track reference.
    bool openSession(const juce::File& file);
    /// Retry opening a session with a replacement backing file.
    bool relinkBackingTrack(const juce::File& file);
    /// Validate and queue the new loop endpoints for the backing transport.
    bool setLoopSelection(LoopSelection next);
    /// Apply playback options using the worker when rebuilding the source may be required.
    bool setPlaybackSettings(AudioFilePlayer::PlaybackSettings settings);
    bool isImporting() const noexcept { return operation.load() == Operation::importTrack; }
    bool isUpdatingLoop() const noexcept { return operation.load() == Operation::updateLoop; }
    bool isUpdatingPlayback() const noexcept { return operation.load() == Operation::updatePlayback; }
    bool isSavingSession() const noexcept { return operation.load() == Operation::saveSession; }
    bool isOpeningSession() const noexcept { return operation.load() == Operation::openSession; }
    bool isChangingTrack() const noexcept { return operation.load() != Operation::idle; }
    ImportStatus importStatus() const;

    AudioFilePlayer& backingTrack() noexcept { return track; }
    Metronome& metronome() noexcept { return click; }
    PitchTuner& tuner() noexcept { return pitch; }
    /// Publish the backing monitor level in dB.
    void setBackingLevel(float decibels) noexcept;
    /// Publish the guitar monitor level in dB.
    void setGuitarLevel(float decibels) noexcept;
    float backingLevel() const noexcept { return backingDb.load(std::memory_order_relaxed); }
    float guitarLevel() const noexcept { return guitarDb.load(std::memory_order_relaxed); }
    MixerSettings mixerSettings(MixerChannel channel) const noexcept;
    /// Publish the selected mixer's strip settings for the audio callback.
    void setMixerSettings(MixerChannel channel, MixerSettings settings) noexcept;
    MixerMeter mixerMeter(MixerChannel channel) const noexcept;
    void setMasterLimiter(bool enabled) noexcept { limiterEnabled.store(enabled, std::memory_order_relaxed); }
    bool masterLimiter() const noexcept { return limiterEnabled.load(std::memory_order_relaxed); }
    void setMixerEnabled(bool enabled) noexcept { mixerEnabled.store(enabled, std::memory_order_relaxed); }
    bool isMixerEnabled() const noexcept { return mixerEnabled.load(std::memory_order_relaxed); }
    juce::String snapshotMixer() const;
    /// Read captured mixer settings and apply validated values to the practice mixer.
    juce::Result restoreMixer(const juce::String& json);
    using BackingTap = juce::FixedSizeFunction<32, void(const juce::AudioBuffer<float>&, int, int)>;
    /// Mix backing and enabled monitor sources into the guitar output. Frame counts refer to the current callback block.
    bool mix(juce::AudioBuffer<float>& output, int linkedFrames = 0, const BackingTap& tap = {}, const float* microphone = nullptr);

private:
    /// Operations serialized by the practice file worker.
    enum class Operation { idle, importTrack, updateLoop, updatePlayback, saveSession, openSession };
    /// Load a session, optionally substituting a user-provided backing file for its original reference.
    bool openSessionWithBacking(juce::File sessionFile, const juce::File& replacement);

    AudioFilePlayer track;
    Metronome click;
    PitchTuner pitch;
    juce::AudioBuffer<float> backing;
    juce::LinearSmoothedValue<float> guitarGain { 1.0f }, backingGain { 0.0f };
    juce::LinearSmoothedValue<float> masterGain { 1.0f }, microphoneGain { 0.0f };
    std::array<juce::LinearSmoothedValue<float>, 4> pans {};
    Limiter masterLimiterDsp;
    bool limiterWasEnabled = false;
    std::atomic<float> backingDb { -12.0f }, guitarDb { 0.0f };
    std::atomic<float> masterDb { 0.0f }, microphoneDb { -12.0f };
    struct MixerState
    {
        std::atomic<float> pan { 0.0f }, peak { 0.0f }, rms { 0.0f };
        std::atomic<unsigned> switches { 0 };
    };
    std::array<MixerState, 4> mixer { MixerState {}, MixerState {}, MixerState {}, MixerState { .switches { 1u } } };
    std::atomic<bool> mixerEnabled { false }, limiterEnabled { false };

    mutable std::mutex imports;
    ImportStatus selected;
    std::atomic<Operation> operation { Operation::idle };
    juce::ThreadPool loader { 1 };
};
} // namespace cyfrin
