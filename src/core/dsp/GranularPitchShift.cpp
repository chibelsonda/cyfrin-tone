#include "core/dsp/GranularPitchShift.h"

#include <cmath>

namespace cyfrin
{
namespace
{
constexpr double hopSeconds = 0.014;
constexpr std::size_t probeCount = 24;
} // namespace

void GranularPitchShift::prepare(double sampleRate, double maximumAgeStep, float cutoff)
{
    hop = static_cast<std::size_t>(std::lround(hopSeconds * sampleRate));
    searchRadius = static_cast<int>(std::lround(0.0065 * sampleRate));
    searchStride = static_cast<int>(std::lround(sampleRate / 12000.0));
    probeStride = static_cast<int>(std::lround(sampleRate / 6000.0));
    centre = maximumAgeStep * static_cast<double>(hop) + searchRadius + 3.0;
    const auto capacity = static_cast<std::size_t>(std::ceil(2.0 * centre))
        + probeCount * static_cast<std::size_t>(probeStride) + 4;
    for (auto& line : lines)
        line.prepare(capacity);
    bandLimit.prepare(sampleRate, cutoff, true);
    configure(1.0, true);
}

void GranularPitchShift::configure(double ratio, bool immediate) noexcept
{
    step = 1.0 - ratio;
    if (immediate)
    {
        current = newGrain();
        previous = { current.age + static_cast<double>(hop) * step, step };
        frame = 0;
    }
}

GranularPitchShift::Grain GranularPitchShift::newGrain() const noexcept
{
    if (step == 0.0)
        return {};
    const auto nominal = centre - static_cast<double>(hop) * step;
    return { nominal, step };
}

double GranularPitchShift::alignmentOffset(double nominal, double reference) const noexcept
{
    // Keep the exact read position when there is enough room for a new overlap.
    const auto continuation = reference - nominal;
    if (std::abs(continuation) <= searchRadius)
        return continuation;

    // Leave a margin inside the continuation range so very small shifts can
    // move back into it instead of repeatedly choosing an integer boundary.
    const auto radius = searchRadius - searchStride;
    // Match a short section of history at both grains' read positions using one
    // offset for the two channels so the stereo image stays coherent.
    const auto sample = [&](std::size_t channel, int age, std::size_t probe)
    {
        return lines[channel].readSample(static_cast<std::size_t>(age)
                                        + (probe + 1) * static_cast<std::size_t>(probeStride));
    };
    const auto nominalAge = static_cast<int>(std::lround(nominal));
    std::array<Stereo, probeCount> source;
    float referenceEnergy = 0.0f;
    for (std::size_t i = 0; i < source.size(); ++i)
    {
        const auto age = static_cast<float>(reference + static_cast<double>((i + 1)
                          * static_cast<std::size_t>(probeStride)));
        for (std::size_t channel = 0; channel < lines.size(); ++channel)
        {
            const auto value = lines[channel].readCubic(age);
            source[i][channel] = value;
            referenceEnergy += value * value;
        }
    }
    if (referenceEnergy < 1.0e-7f)
        return 0.0;

    const auto score = [&](int offset)
    {
        float cross = 0.0f, energy = 0.0f;
        for (std::size_t i = 0; i < source.size(); ++i)
            for (std::size_t channel = 0; channel < lines.size(); ++channel)
            {
                const auto value = sample(channel, nominalAge + offset, i);
                cross += value * source[i][channel];
                energy += value * value;
            }
        return 2.0f * cross / (referenceEnergy + energy);
    };
    int bestOffset = 0;
    auto bestScore = score(0);
    const auto consider = [&](int offset)
    {
        const auto candidate = score(offset);
        if (candidate > bestScore || (candidate == bestScore && std::abs(offset) < std::abs(bestOffset)))
        {
            bestOffset = offset;
            bestScore = candidate;
        }
    };
    for (auto offset = -radius; offset <= radius; offset += searchStride)
        consider(offset);
    const auto first = std::max(-radius, bestOffset - searchStride + 1);
    const auto last = std::min(radius, bestOffset + searchStride - 1);
    for (auto offset = first; offset <= last; ++offset)
        consider(offset);

    // Integer-only alignment can accumulate a pitch error over successive grains.
    auto adjustment = 0.0f;
    if (bestOffset > -radius && bestOffset < radius)
    {
        const auto before = score(bestOffset - 1);
        const auto after = score(bestOffset + 1);
        const auto curvature = before + after - 2.0f * bestScore;
        if (curvature < 0.0f)
            adjustment = std::clamp(0.5f * (before - after) / curvature, -0.5f, 0.5f);
    }
    return static_cast<double>(nominalAge + bestOffset) + adjustment - nominal;
}

Stereo GranularPitchShift::read(Grain grain, Stereo input) const noexcept
{
    if (grain.step == 0.0)
        return input;
    const auto age = static_cast<float>(grain.age);
    return { lines[0].readCubic(age), lines[1].readCubic(age) };
}

Stereo GranularPitchShift::process(Stereo input) noexcept
{
    const auto direct = bandLimit.process(input);
    const auto older = read(previous, input);
    const auto newer = read(current, input);
    const auto position = static_cast<float>(frame) / static_cast<float>(hop);
    const auto fade = position * position * (3.0f - 2.0f * position);
    for (std::size_t channel = 0; channel < input.size(); ++channel)
    {
        lines[channel].push(direct[channel]);
        input[channel] = std::lerp(older[channel], newer[channel], fade);
    }

    previous.age += previous.step;
    current.age += current.step;
    if (++frame == hop)
    {
        frame = 0;
        previous = current;
        current = newGrain();
        if (current.step != 0.0)
            current.age += alignmentOffset(current.age, previous.age);
    }
    return input;
}
} // namespace cyfrin
