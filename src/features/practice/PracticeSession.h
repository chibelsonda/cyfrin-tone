#pragma once

#include "features/practice/Metronome.h"
#include "features/tuner/PitchTuner.h"
#include "infrastructure/devices/AudioFilePlayer.h"

namespace cyfrin
{
class PracticeSession final
{
public:
    static constexpr float minimumMonitorLevel = -60.0f, maximumMonitorLevel = 0.0f;

    struct LoopSelection
    {
        std::optional<double> a, b;
        bool enabled = false;
    };

    struct MissingBacking
    {
        juce::File sessionFile;
        juce::File trackFile;
    };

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

    struct SessionSettings
    {
        juce::File backingTrack;
        LoopSelection loop;
        AudioFilePlayer::PlaybackSettings playback;
        double position = 0.0;
        float backingLevel = -12.0f, guitarLevel = 0.0f;
    };

    ~PracticeSession();
    void prepare(int blockSize, double rate);
    void release();
    bool importBackingTrack(const juce::File& file);
    bool saveSession(const juce::File& file);
    bool openSession(const juce::File& file);
    bool relinkBackingTrack(const juce::File& file);
    bool setLoopSelection(LoopSelection next);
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
    void setBackingLevel(float decibels) noexcept;
    void setGuitarLevel(float decibels) noexcept;
    float backingLevel() const noexcept { return backingDb.load(std::memory_order_relaxed); }
    float guitarLevel() const noexcept { return guitarDb.load(std::memory_order_relaxed); }
    bool mix(juce::AudioBuffer<float>& output, int linkedFrames = 0);

private:
    enum class Operation { idle, importTrack, updateLoop, updatePlayback, saveSession, openSession };
    bool openSessionWithBacking(juce::File sessionFile, const juce::File& replacement);

    AudioFilePlayer track;
    Metronome click;
    PitchTuner pitch;
    juce::AudioBuffer<float> backing;
    juce::LinearSmoothedValue<float> guitarGain { 1.0f }, backingGain { 0.0f };
    std::atomic<float> backingDb { -12.0f }, guitarDb { 0.0f };

    mutable std::mutex imports;
    ImportStatus selected;
    std::atomic<Operation> operation { Operation::idle };
    juce::ThreadPool loader { 1 };
};
} // namespace cyfrin
