#pragma once

#include <juce_audio_formats/juce_audio_formats.h>

#include <memory>

namespace cyfrin
{
// The read-ahead source sees a continuous stream. Only the file position wraps.
class LoopingFileSource final : public juce::PositionableAudioSource
{
public:
    explicit LoopingFileSource(std::unique_ptr<juce::AudioFormatReader> audio);

    void setRegion(juce::int64 firstFrame, juce::int64 pastLastFrame) noexcept;
    void clearRegion() noexcept;
    double fileRate() const noexcept { return reader->sampleRate; }
    juce::int64 fileLength() const noexcept { return reader->lengthInSamples; }
    double regionStart() const noexcept;
    double lastRegionSample() const noexcept;

    void prepareToPlay(int, double) override {}
    void releaseResources() override {}
    void getNextAudioBlock(const juce::AudioSourceChannelInfo& block) override;
    void setNextReadPosition(juce::int64 frame) override { nextFrame = frame; }
    juce::int64 getNextReadPosition() const override { return nextFrame; }
    juce::int64 getTotalLength() const override { return length; }
    bool isLooping() const override { return looping; }

private:
    void fadeEdges(const juce::AudioSourceChannelInfo& block, int offset, int frames, juce::int64 position) const;

    std::unique_ptr<juce::AudioFormatReader> reader;
    juce::int64 first = 0, length = 0, nextFrame = 0;
    int fadeFrames = 0;
    bool looping = false;
};
} // namespace cyfrin
