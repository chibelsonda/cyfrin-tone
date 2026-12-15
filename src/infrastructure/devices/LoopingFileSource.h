#pragma once

#include <juce_audio_formats/juce_audio_formats.h>

#include <memory>

namespace cyfrin
{
// The read-ahead source sees a continuous stream. Only the file position wraps.
/// Owns the file reader and adapts it to JUCE positionable playback with an optionally repeating frame region.
class LoopingFileSource final : public juce::PositionableAudioSource
{
public:
    /// Take ownership of the reader for transport playback.
    explicit LoopingFileSource(std::unique_ptr<juce::AudioFormatReader> audio);

    /// Select a half-open loop in source sample frames.
    void setRegion(juce::int64 firstFrame, juce::int64 pastLastFrame) noexcept;
    /// Restore playback over the full source extent.
    void clearRegion() noexcept;
    double fileRate() const noexcept { return reader->sampleRate; }
    juce::int64 fileLength() const noexcept { return reader->lengthInSamples; }
    /// Return the loop start in seconds, or zero without a loop.
    double regionStart() const noexcept;
    /// Return the time in seconds of the last sample in the playback region.
    double lastRegionSample() const noexcept;

    void prepareToPlay(int, double) override {}
    void releaseResources() override {}
    /// Read the requested output frames from the file source and wrap at an active loop boundary.
    void getNextAudioBlock(const juce::AudioSourceChannelInfo& block) override;
    void setNextReadPosition(juce::int64 frame) override { nextFrame = frame; }
    juce::int64 getNextReadPosition() const override { return nextFrame; }
    juce::int64 getTotalLength() const override { return length; }
    bool isLooping() const override { return looping; }

private:
    /// Apply short boundary fades at positions that come from the enabled loop.
    void fadeEdges(const juce::AudioSourceChannelInfo& block, int offset, int frames, juce::int64 position) const;

    std::unique_ptr<juce::AudioFormatReader> reader;
    juce::int64 first = 0, length = 0, nextFrame = 0;
    int fadeFrames = 0;
    bool looping = false;
};
} // namespace cyfrin
