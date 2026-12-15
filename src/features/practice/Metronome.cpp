#include "features/practice/Metronome.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace cyfrin
{
void Metronome::prepare(double rate)
{
    if (!std::isfinite(rate) || rate < 8000.0 || rate > 192000.0)
    {
        release();
        return;
    }

    constexpr double duration = 0.024, attack = 0.0015;
    sampleRate = rate;
    const auto frames = static_cast<int>(std::ceil(rate * duration));
    click.setSize(2, frames);
    for (int channel = 0; channel < click.getNumChannels(); ++channel)
    {
        const auto accent = channel == 0;
        const auto pitch = accent ? 1760.0 : 1174.66;
        const auto amplitude = accent ? 0.65 : 0.45;
        auto* samples = click.getWritePointer(channel);
        for (int i = 0; i < frames; ++i)
        {
            const auto seconds = i / rate;
            const auto envelope = std::min(seconds / attack, 1.0)
                * std::exp(-200.0 * seconds) * (1.0 - seconds / duration);
            samples[i] = static_cast<float>(amplitude * envelope * std::sin(2.0 * std::numbers::pi * pitch * seconds));
        }
    }
    gain.reset(rate, 0.02);
    restart();
    prepared.store(true, std::memory_order_relaxed);
}

void Metronome::release() noexcept
{
    prepared.store(false, std::memory_order_relaxed);
    restart();
}

void Metronome::restart() noexcept
{
    samplesPerBeat = samplesUntilBeat = 0.0;
    nextBeat = 0;
    clickPosition = click.getNumSamples();
    beat.store(0, std::memory_order_relaxed);
}

void Metronome::setLevel(float decibels) noexcept
{
    if (std::isfinite(decibels))
        levelDb.store(std::clamp(decibels, minimumLevel, maximumLevel), std::memory_order_relaxed);
}

bool Metronome::mix(juce::AudioBuffer<float>& output, double bpm, bool countIn) noexcept
{
    if (!isEnabled() && !countIn)
    {
        if (samplesPerBeat > 0.0)
            restart();
        return false;
    }
    if (!isPrepared() || output.getNumChannels() == 0 || output.getNumSamples() == 0
        || !std::isfinite(bpm) || bpm <= 0.0)
        return false;

    const auto period = 60.0 * sampleRate / bpm;
    const auto targetGain = juce::Decibels::decibelsToGain(level(), minimumLevel);
    if (samplesPerBeat > 0.0)
    {
        samplesUntilBeat *= period / samplesPerBeat;
        gain.setTargetValue(targetGain);
    }
    else
    {
        gain.setCurrentAndTargetValue(targetGain);
    }
    samplesPerBeat = period;

    auto* left = output.getWritePointer(0);
    auto* right = output.getNumChannels() > 1 ? output.getWritePointer(1) : nullptr;
    const auto clickFrames = click.getNumSamples();
    bool mixed = false;
    for (int i = 0; i < output.getNumSamples(); ++i)
    {
        if (samplesUntilBeat <= 0.0)
        {
            clickChannel = nextBeat == 0 ? 0 : 1;
            clickPosition = 0;
            beat.store(nextBeat + 1, std::memory_order_relaxed);
            nextBeat = (nextBeat + 1) % beatsPerBar;
            samplesUntilBeat += period;
        }
        const auto volume = gain.getNextValue();
        if (clickPosition < clickFrames)
        {
            const auto sample = click.getSample(clickChannel, clickPosition++) * volume;
            left[i] = std::clamp(left[i] + sample, -1.0f, 1.0f);
            if (right)
                right[i] = std::clamp(right[i] + sample, -1.0f, 1.0f);
            mixed = true;
        }
        samplesUntilBeat -= 1.0;
    }
    return mixed;
}
void Metronome::mixTimeline(juce::AudioBuffer<float>& output, int offset, int frames, std::int64_t start, double bpm) noexcept
{
    if (!isEnabled() || !isPrepared() || frames <= 0 || output.getNumChannels() == 0 || !std::isfinite(bpm) || bpm <= 0.0)
        return;

    const auto period = 60.0 * sampleRate / bpm;
    const auto volume = juce::Decibels::decibelsToGain(level(), minimumLevel);
    auto* left = output.getWritePointer(0, offset);
    auto* right = output.getNumChannels() > 1 ? output.getWritePointer(1, offset) : nullptr;
    const auto end = start + frames;
    // Locate the preceding beat from the timeline origin. Rounding the full beat position limits drift to one sample.
    auto beatIndex = static_cast<std::int64_t>(std::floor(static_cast<double>(start) / period));
    for (auto onset = std::llround(beatIndex * period); onset < end; onset = std::llround(++beatIndex * period))
    {
        const auto accent = beatIndex % beatsPerBar == 0;
        const auto* samples = click.getReadPointer(accent ? 0 : 1);
        const auto stop = std::min<std::int64_t>(end, onset + click.getNumSamples());
        for (auto frame = std::max<std::int64_t>(start, onset); frame < stop; ++frame)
        {
            const auto sample = samples[frame - onset] * volume;
            left[frame - start] += sample;
            if (right)
                right[frame - start] += sample;
        }
    }
}

} // namespace cyfrin
