#include "infrastructure/devices/PitchPreservingSource.h"

#include "infrastructure/devices/LoopingFileSource.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <numbers>

namespace cyfrin
{
PitchPreservingSource::PitchPreservingSource(LoopingFileSource& source, double speed)
    : reader(source),
      length(std::max<juce::int64>(1, std::llround(static_cast<double>(source.getTotalLength()) / speed))),
      ratio(static_cast<double>(source.getTotalLength()) / static_cast<double>(length)),
      hopSize(juce::roundToInt(0.032 * source.fileRate())), searchRadius(hopSize / 2),
      searchStride(std::max(1, juce::roundToInt(source.fileRate() / 12000.0))),
      window(2, 2 * hopSize + 2 * searchRadius), tail(2, hopSize), hop(2, hopSize),
      crossfade(static_cast<std::size_t>(hopSize)), hopOffset(hopSize)
{
    for (int i = 0; i < hopSize; ++i)
        crossfade[static_cast<std::size_t>(i)] =
            0.5f - 0.5f * std::cos(std::numbers::pi_v<float> * static_cast<float>(i) / static_cast<float>(hopSize - 1));
}

bool PitchPreservingSource::isLooping() const
{
    return reader.isLooping();
}

void PitchPreservingSource::setNextReadPosition(juce::int64 frame)
{
    nextFrame = std::max<juce::int64>(0, frame);
    hopOffset = hopSize;
    windowReady = tailReady = false;
}

void PitchPreservingSource::fillWindow(juce::int64 first)
{
    const auto size = window.getNumSamples();
    const auto displacement = first - windowStart;
    const auto retained = windowReady && displacement >= 0 && displacement < size
        ? size - static_cast<int>(displacement) : 0;
    if (retained == size)
        return;
    if (retained > 0)
        for (int channel = 0; channel < window.getNumChannels(); ++channel)
            std::memmove(window.getWritePointer(channel), window.getReadPointer(channel, static_cast<int>(displacement)),
                         static_cast<std::size_t>(retained) * sizeof(float));

    if (reader.getNextReadPosition() != first + retained)
        reader.setNextReadPosition(first + retained);
    reader.getNextAudioBlock({ &window, retained, size - retained });
    for (int channel = 0; channel < window.getNumChannels(); ++channel)
    {
        auto* samples = window.getWritePointer(channel);
        for (int i = retained; i < size; ++i)
            if (!std::isfinite(samples[i]))
                samples[i] = 0.0f;
    }
    windowStart = first;
    windowReady = true;
}

int PitchPreservingSource::findOverlap(int nominalOffset) const noexcept
{
    // Match the two channels together so stereo phase is retained through each splice.
    const auto* left = tail.getReadPointer(0);
    const auto* right = tail.getReadPointer(1);
    const auto tailEnergy = [&](int step)
    {
        float energy = 0.0f;
        for (int i = 0; i < hopSize; i += step)
            energy += left[i] * left[i] + right[i] * right[i];
        return energy;
    };
    const auto score = [&](int offset, int step, float referenceEnergy)
    {
        const auto* candidateLeft = window.getReadPointer(0, offset);
        const auto* candidateRight = window.getReadPointer(1, offset);
        float energy = 0.0f, dot = 0.0f;
        for (int i = 0; i < hopSize; i += step)
        {
            const auto l = candidateLeft[i], r = candidateRight[i];
            energy += l * l + r * r;
            dot += left[i] * l + right[i] * r;
        }
        const auto distance = static_cast<float>(std::abs(offset - nominalOffset)) / static_cast<float>(searchRadius);
        return energy > 1.0e-8f ? dot / std::sqrt(referenceEnergy * energy) - 0.015f * distance : -2.0f;
    };

    const auto energy = tailEnergy(searchStride);
    if (energy <= 1.0e-8f)
        return nominalOffset;

    auto bestOffset = nominalOffset;
    auto bestScore = score(bestOffset, searchStride, energy);
    for (int offset = 0; offset <= nominalOffset + searchRadius; offset += searchStride)
    {
        const auto match = score(offset, searchStride, energy);
        if (match > bestScore)
        {
            bestScore = match;
            bestOffset = offset;
        }
    }

    const auto fullEnergy = tailEnergy(1);
    const auto first = std::max(0, bestOffset - searchStride);
    const auto last = std::min(nominalOffset + searchRadius, bestOffset + searchStride);
    bestScore = score(bestOffset, 1, fullEnergy);
    for (int offset = first; offset <= last; ++offset)
    {
        const auto match = score(offset, 1, fullEnergy);
        if (match > bestScore)
        {
            bestScore = match;
            bestOffset = offset;
        }
    }
    return bestOffset;
}

void PitchPreservingSource::renderHop()
{
    // Place each hop on the nominal source timeline. Search offsets cannot accumulate into tempo drift.
    const auto nominal = std::llround(static_cast<double>(nextFrame) * ratio);
    const auto first = std::max<juce::int64>(0, nominal - searchRadius);
    fillWindow(first);
    const auto nominalOffset = static_cast<int>(nominal - first);
    const auto offset = tailReady ? findOverlap(nominalOffset) : nominalOffset;
    for (int channel = 0; channel < hop.getNumChannels(); ++channel)
    {
        const auto* samples = window.getReadPointer(channel, offset);
        const auto* previous = tail.getReadPointer(channel);
        auto* output = hop.getWritePointer(channel);
        if (tailReady)
            for (int i = 0; i < hopSize; ++i)
                output[i] = std::lerp(previous[i], samples[i], crossfade[static_cast<std::size_t>(i)]);
        else
            std::copy_n(samples, hopSize, output);
        tail.copyFrom(channel, 0, samples + hopSize, hopSize);
    }
    tailReady = true;
    hopOffset = 0;
}

void PitchPreservingSource::getNextAudioBlock(const juce::AudioSourceChannelInfo& block)
{
    for (int offset = 0; offset < block.numSamples;)
    {
        const auto available = block.numSamples - offset;
        const auto remaining = isLooping() ? available : std::max<juce::int64>(0, length - nextFrame);
        if (remaining == 0)
        {
            block.buffer->clear(block.startSample + offset, available);
            nextFrame += available;
            return;
        }

        if (hopOffset == hopSize)
            renderHop();
        const auto count = static_cast<int>(std::min<juce::int64>(std::min(available, hopSize - hopOffset), remaining));
        for (int channel = 0; channel < block.buffer->getNumChannels(); ++channel)
        {
            if (channel < hop.getNumChannels())
                block.buffer->copyFrom(channel, block.startSample + offset, hop, channel, hopOffset, count);
            else
                block.buffer->clear(channel, block.startSample + offset, count);
        }
        nextFrame += count;
        hopOffset += count;
        offset += count;
    }
}
} // namespace cyfrin
