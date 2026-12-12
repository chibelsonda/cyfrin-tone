#include "features/looper/LoopExport.h"

#include "core/dsp/LoopFade.h"
#include "infrastructure/devices/AudioFileWriter.h"

#include <algorithm>
#include <cmath>

namespace cyfrin
{
juce::Result exportLoop(const PerformanceLooper::Recording& loop, const juce::File& destination)
{
    if (loop.frames.empty())
        return juce::Result::fail("Finish recording or overdubbing before exporting the loop.");
    if (!std::isfinite(loop.sampleRate) || loop.sampleRate < 8000.0 || loop.sampleRate > 192000.0
        || static_cast<double>(loop.frames.size()) > loop.sampleRate * PerformanceLooper::maximumSeconds)
        return juce::Result::fail("The captured loop is outside the supported sample rate or duration.");

    if (!destination.hasFileExtension("wav") || !destination.getParentDirectory().isDirectory() || destination.isDirectory())
        return juce::Result::fail("Choose a WAV file in an existing folder.");

    juce::TemporaryFile temporary(destination);
    juce::WavAudioFormat wav;
    const auto options = juce::AudioFormatWriterOptions{}
        .withSampleRate(loop.sampleRate).withNumChannels(2).withBitsPerSample(24);
    const auto result = writeAudioFile(temporary.getFile(), wav, options, [&](juce::AudioFormatWriter& writer)
    {
        constexpr int blockSize = 4096;
        juce::AudioBuffer<float> buffer(2, blockSize);
        auto* left = buffer.getWritePointer(0);
        auto* right = buffer.getWritePointer(1);
        const auto length = static_cast<int>(loop.frames.size());
        const auto fade = loopFadeFrames(loop.sampleRate, length);
        const auto pcmSample = [](float sample) { return std::isfinite(sample) ? std::clamp(sample, -1.0f, 1.0f) : 0.0f; };
        for (int offset = 0; offset < length; offset += blockSize)
        {
            if (audioFileJobCancelled())
                return juce::Result::fail("Export canceled.");
            const auto count = std::min(blockSize, length - offset);
            for (int i = 0; i < count; ++i)
            {
                const auto& frame = loop.frames[static_cast<std::size_t>(offset + i)];
                const auto gain = loopEdgeGain(offset + i, length, fade);
                left[i] = pcmSample(gain * frame[0]);
                right[i] = pcmSample(gain * frame[1]);
            }
            if (!writer.writeFromAudioSampleBuffer(buffer, 0, count))
                return juce::Result::fail("Could not write the loop audio.");
        }
        return juce::Result::ok();
    });
    if (result.failed())
        return result;
    if (audioFileJobCancelled())
        return juce::Result::fail("Export canceled.");
    if (!temporary.overwriteTargetFileWithTemporary())
        return juce::Result::fail("Could not save the WAV to " + destination.getFullPathName());
    return juce::Result::ok();
}
} // namespace cyfrin
