#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>

namespace cyfrin
{
class Metronome final
{
public:
    static constexpr int beatsPerBar = 4;
    static constexpr float minimumLevel = -60.0f, maximumLevel = 0.0f;

    void prepare(double rate);
    void release() noexcept;
    void restart() noexcept;
    void setEnabled(bool value) noexcept { enabled.store(value, std::memory_order_relaxed); }
    bool isEnabled() const noexcept { return enabled.load(std::memory_order_relaxed); }
    bool isPrepared() const noexcept { return prepared.load(std::memory_order_relaxed); }
    void setLevel(float decibels) noexcept;
    float level() const noexcept { return levelDb.load(std::memory_order_relaxed); }
    int activeBeat() const noexcept { return beat.load(std::memory_order_relaxed); }

    bool mix(juce::AudioBuffer<float>& output, double bpm, bool countIn = false) noexcept;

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
