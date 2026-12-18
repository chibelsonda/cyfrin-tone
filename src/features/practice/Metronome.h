#pragma once

#include "core/audio/Tempo.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>
#include <cstdint>

namespace cyfrin
{
/// Mixes a local click into the monitor buffer using the current transport tempo.
class Metronome final
{
public:
    static constexpr int beatsPerBar = MusicalMeter {}.beats;
    static constexpr float minimumLevel = -60.0f, maximumLevel = 0.0f;

    /// Allocate and initialize the click for the sample rate in Hz before processing.
    void prepare(double rate);
    /// Release the click resources for the previous audio format.
    void release() noexcept;
    /// Request a fresh beat phase on the audio side.
    void restart() noexcept;
    void setEnabled(bool value) noexcept { enabled.store(value, std::memory_order_relaxed); }
    bool isEnabled() const noexcept { return enabled.load(std::memory_order_relaxed); }
    bool isPrepared() const noexcept { return prepared.load(std::memory_order_relaxed); }
    /// Set click output level in amplitude dB.
    void setLevel(float decibels) noexcept;
    float level() const noexcept { return levelDb.load(std::memory_order_relaxed); }
    int activeBeat() const noexcept { return beat.load(std::memory_order_relaxed); }

    /// Add a transport-relative click using quarter notes per minute. Count-in plays denominator beats even when the click is disabled.
    bool mix(juce::AudioBuffer<float>& output, double bpm, bool countIn = false, MusicalMeter meter = {}) noexcept;

    /// Add the click to a contiguous project range using absolute sample position and tempo in BPM.
    /// @param countIn Force clicks only during the portion of pre-roll overlapping the count-in.
    /// Call on the audio thread after advancing the arrangement. Each pass starts at the loop's beat phase.
    void mixTimeline(juce::AudioBuffer<float>& output, int offset, int frames, std::int64_t start, double bpm,
                     MusicalMeter meter = {}, bool countIn = false) noexcept;

private:
    juce::AudioBuffer<float> click;
    juce::LinearSmoothedValue<float> gain;
    double sampleRate = 0.0, samplesPerBeat = 0.0, samplesUntilBeat = 0.0;
    int nextBeat = 0, clickChannel = 0, clickPosition = 0;
    std::atomic<bool> enabled { false }, prepared { false };
    std::atomic<float> levelDb { -12.0f };
    std::atomic<int> beat { 0 };
};
} // namespace cyfrin
