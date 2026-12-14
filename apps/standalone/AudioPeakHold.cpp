#include "apps/standalone/AudioPeakHold.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cyfrin
{
void AudioPeakHold::setSampleRate(double sampleRate) noexcept
{
    const auto valid = std::isfinite(sampleRate) && sampleRate >= 1.0
        && sampleRate <= std::numeric_limits<int>::max() / holdSeconds;
    holdFrames = valid ? static_cast<int>(std::lround(sampleRate * holdSeconds)) : 0;
    inputHold = outputHold = {};
}

void AudioPeakHold::setEnabled(bool shouldMeasure) noexcept
{
    enabled = shouldMeasure;
    inputHold = outputHold = {};
}

void AudioPeakHold::processInput(const float* const* channels, int channelCount, int frames) noexcept
{
    process(inputHold, channels, channelCount, frames);
}

void AudioPeakHold::processOutput(const float* const* channels, int channelCount, int frames) noexcept
{
    process(outputHold, channels, channelCount, frames);
}

AudioPeakHold::Reading AudioPeakHold::input() const noexcept { return inputHold.reading(); }
AudioPeakHold::Reading AudioPeakHold::output() const noexcept { return outputHold.reading(); }

void AudioPeakHold::process(Hold& hold, const float* const* channels, int channelCount, int frames) const noexcept
{
    if (!enabled || holdFrames == 0 || frames <= 0)
        return;
    if (channels == nullptr || channelCount <= 0)
    {
        hold = {};
        return;
    }

    const auto firstFrame = std::max(0, frames - holdFrames);
    float blockPeak = 0.0f;
    int lastPeak = firstFrame;
    int lastClip = -1;
    for (int channel = 0; channel < channelCount; ++channel)
    {
        const auto* samples = channels[channel];
        if (samples == nullptr)
            continue;
        for (int frame = firstFrame; frame < frames; ++frame)
        {
            const auto level = std::abs(samples[frame]);
            if (!std::isfinite(level))
                continue;
            if (level > blockPeak || (level == blockPeak && frame > lastPeak))
            {
                blockPeak = level;
                lastPeak = frame;
            }
            if (level >= clipLevel)
                lastClip = std::max(lastClip, frame);
        }
    }

    hold.peakFrames = std::max(0, hold.peakFrames - frames);
    if (hold.peakFrames == 0 || blockPeak >= hold.peak)
    {
        hold.peak = blockPeak;
        hold.peakFrames = std::max(0, holdFrames - (frames - 1 - lastPeak));
    }
    hold.clipFrames = lastClip >= 0 ? std::max(0, holdFrames - (frames - 1 - lastClip))
                                   : std::max(0, hold.clipFrames - frames);
}
} // namespace cyfrin
