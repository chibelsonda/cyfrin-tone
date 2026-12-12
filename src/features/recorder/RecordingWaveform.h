#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <cstdint>
#include <mutex>
#include <vector>

namespace cyfrin
{
// The disk writer accumulates peaks from committed audio. The message thread takes copies for display.
class RecordingWaveform final
{
public:
    struct Peaks
    {
        float minimum = 0, maximum = 0;
        void include(Peaks other) noexcept;
    };
    struct Bin { Peaks dry, processed; };
    struct Stem { int firstChannel, channels; };
    struct Preview
    {
        int rate = 0, framesPerBin = 0;
        std::int64_t frames = 0;
        std::vector<Bin> bins;
    };
    static constexpr std::size_t capacity = 2048;

    void reset(int sampleRate);
    void append(const juce::AudioBuffer<float>& audio, int start, int count, Stem dry, Stem processed);
    void copyTo(Preview& destination) const;

private:
    mutable std::mutex mutex;
    std::array<Bin, capacity> bins {};
    std::size_t used = 0;
    int rate = 0, framesPerBin = 1, partialFrames = 0;
    std::int64_t frames = 0;
};
} // namespace cyfrin
