#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <vector>

namespace cyfrin
{
class LoopingFileSource;

// Produces a time-stretched stream on the file read-ahead thread.
class PitchPreservingSource final : public juce::PositionableAudioSource
{
public:
    PitchPreservingSource(LoopingFileSource& input, double speed);

    double sourceFramesPerOutputFrame() const noexcept { return ratio; }
    void prepareToPlay(int, double) override {}
    void releaseResources() override {}
    void getNextAudioBlock(const juce::AudioSourceChannelInfo& block) override;
    void setNextReadPosition(juce::int64 position) override;
    juce::int64 getNextReadPosition() const override { return nextFrame; }
    juce::int64 getTotalLength() const override { return length; }
    bool isLooping() const override;

private:
    void fillWindow(juce::int64 first);
    int findOverlap(int nominalOffset) const noexcept;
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
