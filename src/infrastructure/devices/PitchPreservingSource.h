#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <vector>

namespace cyfrin
{
class LoopingFileSource;

// Produces a time-stretched stream on the file read-ahead thread.
/// Positionable time-stretch source using overlapping windows to adjust playback speed while retaining pitch.
class PitchPreservingSource final : public juce::PositionableAudioSource
{
public:
    /// Borrow the underlying file source and set the playback speed ratio.
    PitchPreservingSource(LoopingFileSource& input, double speed);

    double sourceFramesPerOutputFrame() const noexcept { return ratio; }
    void prepareToPlay(int, double) override {}
    void releaseResources() override {}
    /// Synthesize time-stretched output for the requested block using the preallocated overlap windows.
    void getNextAudioBlock(const juce::AudioSourceChannelInfo& block) override;
    /// Seek to a new output sample-frame position and reset pending overlap state.
    void setNextReadPosition(juce::int64 position) override;
    juce::int64 getNextReadPosition() const override { return nextFrame; }
    juce::int64 getTotalLength() const override { return length; }
    bool isLooping() const override;

private:
    /// Read the input window beginning at the supplied source sample frame.
    void fillWindow(juce::int64 first);
    /// Search candidate offsets around the nominal source position for the best overlap.
    int findOverlap(int nominalOffset) const noexcept;
    /// Overlap the next source window and advance the synthesis position.
    void renderHop();

    LoopingFileSource& reader;
    const juce::int64 length;
    const double ratio;
    const int hopSize, searchRadius, searchStride;
    juce::AudioBuffer<float> window, tail, hop;
    std::vector<float> crossfade;
    juce::int64 nextFrame = 0, windowStart = 0;
    int hopOffset;
    bool windowReady = false, tailReady = false;
};
} // namespace cyfrin
