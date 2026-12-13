#include "features/effects/modulation/DimensionChorus.h"

#include <cmath>

namespace cyfrin
{
namespace
{
constexpr float shortTap = 6.75f, longTap = 11.25f;
constexpr float shortSweep = 0.80f, longSweep = 0.58f;
constexpr float sweepHertz = 0.48f;
} // namespace

void DimensionChorus::prepare(double sampleRate)
{
    samplesPerMillisecond = static_cast<float>(sampleRate / 1000.0);
    wetLow = {};
    wetHigh = {};
    lowCoefficient = lowpassCoefficient(140.0f, sampleRate);
    highCoefficient = lowpassCoefficient(7100.0f, sampleRate);
    lfo.prepare(sampleRate);
    lfo.configure(sweepHertz, 0.0f, true);
    const auto capacity = static_cast<std::size_t>(std::ceil((longTap + longSweep) * samplesPerMillisecond)) + 4;
    for (auto& line : lines)
        line.prepare(capacity);
    for (auto* control : { &depth, &width, &mix })
        setSpeed(*control, 20.0f, sampleRate);
    configure(defaults(), true);
}

void DimensionChorus::configure(const Values& values, bool immediate) noexcept
{
    update(depth, param(values, Param::dimensionChorusDepth) * 0.01f, immediate);
    update(width, param(values, Param::dimensionChorusWidth) * 0.01f, immediate);
    // Leave the direct sound audible even at full Mix.
    update(mix, param(values, Param::dimensionChorusMix) * 0.0045f, immediate);
}

Stereo DimensionChorus::process(Stereo input) noexcept
{
    const auto sweep = depth.next() * lfo.next().front();
    const Stereo modulation { sweep, -sweep };
    Stereo wet {};
    for (std::size_t channel = 0; channel < input.size(); ++channel)
    {
        auto& line = lines[channel];
        // The two voices bend in opposite directions, mirrored across the stereo field.
        const auto early = line.readCubic((shortTap + shortSweep * modulation[channel]) * samplesPerMillisecond);
        const auto late = line.readCubic((longTap - longSweep * modulation[channel]) * samplesPerMillisecond);
        line.push(input[channel]);
        const auto delayed = std::lerp(early, late, 0.38f);
        wet[channel] = wetHigh[channel].process(delayed - wetLow[channel].process(delayed, lowCoefficient),
                                                highCoefficient);
    }
    // Scale only the delayed side signal so folding to mono keeps the same balance.
    const auto center = (wet[0] + wet[1]) * 0.5f;
    const auto side = (wet[0] - wet[1]) * (0.5f * width.next());
    const auto amount = mix.next();
    return { std::lerp(input[0], center + side, amount), std::lerp(input[1], center - side, amount) };
}
} // namespace cyfrin
