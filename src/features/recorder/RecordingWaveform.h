#pragma once

#include "features/recorder/RecorderInputs.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <cstdint>
#include <mutex>
#include <span>
#include <vector>

namespace cyfrin
{
/// Collects bounded peak summaries for the live Recorder timeline. The file writer appends samples and the UI reads copies.
class RecordingWaveform final
{
public:
    /// Minimum and maximum amplitude for the available stem channels.
    struct Peaks
    {
        float minimum = 0, maximum = 0;
        void include(Peaks other) noexcept;
    };
    /// Peak envelopes for simultaneous inputs covering an identical time interval.
    struct Bin
    {
        Peaks dry, processed, secondRig;
        std::array<Peaks, maximumRecorderInputs - 1> additional {};
    };
    /// Channel slice identifying one audio stem in the writer buffer.
    struct Stem { int firstChannel, channels; };
    /// Copied peak bins and timing data for a Recorder view.
    struct Preview
    {
        int rate = 0, framesPerBin = 0;
        std::int64_t frames = 0;
        std::vector<Bin> bins;
    };
    static constexpr std::size_t capacity = 2048;

    /// Clear existing waveform history and start a timeline at the sample rate in Hz.
    void reset(int sampleRate);
    /// Accumulate peaks from a contiguous region of the writer buffer.
    /// @param additional Input stems in the same order as the take's arrangement journal.
    void append(const juce::AudioBuffer<float>& audio, int start, int count, Stem dry, Stem processed,
                std::span<const Stem> additional = {}, Stem secondRig = { 0, 0 });
    /// Copy accumulated bins for display on the message thread under the waveform mutex.
    void copyTo(Preview& destination) const;

private:
    mutable std::mutex mutex;
    std::array<Bin, capacity> bins {};
    std::size_t used = 0;
    int rate = 0, framesPerBin = 1, partialFrames = 0;
    std::int64_t frames = 0;
};
} // namespace cyfrin
