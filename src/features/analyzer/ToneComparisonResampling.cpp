#include "features/analyzer/ToneComparisonResampling.h"

#include "core/audio/Engine.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace cyfrin
{
Wave resampleComparison(Wave audio, unsigned rate, std::stop_token stop)
{
    if (stop.stop_requested())
        throw std::runtime_error("Comparison canceled.");
    if (audio.rate < Engine::minimumSampleRate || audio.rate > Engine::maximumSampleRate
        || rate < Engine::minimumSampleRate || rate > Engine::maximumSampleRate || audio.left.empty()
        || (!audio.right.empty() && audio.right.size() != audio.left.size()))
        throw std::runtime_error("Expected a mono or stereo comparison at a supported sample rate.");
    if (audio.rate == rate)
        return audio;

    const auto ratio = static_cast<double>(audio.rate) / rate;
    const auto outputSize = static_cast<double>(audio.left.size()) / ratio;
    if (audio.left.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())
        || outputSize < 1.0 || outputSize > std::numeric_limits<int>::max())
        throw std::runtime_error("Comparison length is outside the supported range.");

    const auto channels = audio.right.empty() ? 1 : 2;
    const auto frames = static_cast<int>(std::lround(outputSize));
    float* input[] { audio.left.data(), audio.right.data() };
    juce::AudioBuffer<float> inputView(input, channels, static_cast<int>(audio.left.size()));
    juce::MemoryAudioSource source(inputView, false);
    juce::ResamplingAudioSource resampler(&source, false, channels);
    constexpr int blockSize = 4096;
    resampler.setResamplingRatio(ratio);
    resampler.prepareToPlay(blockSize, rate);

    Wave result { rate, std::vector<float>(static_cast<std::size_t>(frames)), {} };
    if (channels == 2)
        result.right.resize(static_cast<std::size_t>(frames));
    float* output[] { result.left.data(), result.right.data() };
    juce::AudioBuffer<float> outputView(output, channels, frames);
    const juce::ScopedNoDenormals noDenormals;
    for (int offset = 0; offset < frames;)
    {
        if (stop.stop_requested())
            throw std::runtime_error("Comparison canceled.");
        const auto count = std::min(blockSize, frames - offset);
        resampler.getNextAudioBlock({ &outputView, offset, count });
        offset += count;
    }
    return result;
}
} // namespace cyfrin
