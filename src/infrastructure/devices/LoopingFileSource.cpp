#include "infrastructure/devices/LoopingFileSource.h"
#include "core/dsp/LoopFade.h"

#include <algorithm>

namespace cyfrin
{
LoopingFileSource::LoopingFileSource(std::unique_ptr<juce::AudioFormatReader> audio) : reader(std::move(audio))
{
    clearRegion();
}

void LoopingFileSource::setRegion(juce::int64 firstFrame, juce::int64 pastLastFrame) noexcept
{
    first = firstFrame;
    length = pastLastFrame - firstFrame;
    nextFrame = 0;
    fadeFrames = loopFadeFrames(fileRate(), length);
    looping = true;
}

void LoopingFileSource::clearRegion() noexcept
{
    first = nextFrame = 0;
    length = fileLength();
    fadeFrames = 0;
    looping = false;
}

double LoopingFileSource::regionStart() const noexcept
{
    return static_cast<double>(first) / fileRate();
}

double LoopingFileSource::lastRegionSample() const noexcept
{
    return static_cast<double>(first + length - 1) / fileRate();
}

void LoopingFileSource::getNextAudioBlock(const juce::AudioSourceChannelInfo& block)
{
    for (int offset = 0; offset < block.numSamples;)
    {
        const auto position = looping ? nextFrame % length : nextFrame;
        const auto frames = static_cast<int>(std::min<juce::int64>(block.numSamples - offset,
                                                                  std::max<juce::int64>(0, length - position)));
        if (frames == 0)
        {
            block.buffer->clear(block.startSample + offset, block.numSamples - offset);
            nextFrame += block.numSamples - offset;
            break;
        }

        if (reader->read(block.buffer, block.startSample + offset, frames, first + position, true, true))
        {
            if (fadeFrames > 0 && (position < fadeFrames || position + frames > length - fadeFrames))
                fadeEdges(block, offset, frames, position);
        }
        else
        {
            block.buffer->clear(block.startSample + offset, frames);
        }
        offset += frames;
        nextFrame += frames;
    }
}

void LoopingFileSource::fadeEdges(const juce::AudioSourceChannelInfo& block, int offset, int frames,
                                  juce::int64 position) const
{
    for (int i = 0; i < frames; ++i)
    {
        const auto gain = loopEdgeGain(position + i, length, fadeFrames);
        if (gain != 1.0f)
            for (int channel = 0; channel < block.buffer->getNumChannels(); ++channel)
                block.buffer->getWritePointer(channel)[block.startSample + offset + i] *= gain;
    }
}
} // namespace cyfrin
