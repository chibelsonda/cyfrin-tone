#include "features/effects/modulation/StereoChorus.h"

#include <cmath>

namespace cyfrin
{
namespace
{
constexpr float centerMilliseconds = 14.0f;
constexpr float excursionMilliseconds = 8.0f;
} // namespace

void StereoChorus::prepare(double sampleRate)
{
    samplesPerMillisecond = static_cast<float>(sampleRate / 1000.0);
    lfo.prepare(sampleRate);
    wetLow = {};
    wetHigh = {};
    lowCoefficient = lowpassCoefficient(100.0f, sampleRate);
    highCoefficient = lowpassCoefficient(7800.0f, sampleRate);
    const auto capacity = static_cast<std::size_t>((centerMilliseconds + excursionMilliseconds) * samplesPerMillisecond) + 4;
    for (auto& line : lines)
        line.prepare(capacity);
    for (auto* control : { &depth, &mix })
        setSpeed(*control, 20.0f, sampleRate);
}

void StereoChorus::configure(const Values& values, bool immediate) noexcept
{
    lfo.configure(param(values, Param::chorusRate), param(values, Param::chorusWidth), immediate);
    update(depth, param(values, Param::chorusDepth) * (excursionMilliseconds / 100.0f), immediate);
    update(mix, param(values, Param::chorusMix) * 0.01f, immediate);
}

Stereo StereoChorus::process(Stereo input) noexcept
{
    const auto modulation = lfo.next();
    const auto excursion = depth.next();
    const auto amount = mix.next();
    for (std::size_t i = 0; i < input.size(); ++i)
    {
        const auto delay = (centerMilliseconds + excursion * modulation[i]) * samplesPerMillisecond;
        const auto wet = lines[i].readCubic(delay);
        lines[i].push(input[i]);
        const auto colored = wetHigh[i].process(wet - wetLow[i].process(wet, lowCoefficient), highCoefficient);
        input[i] = std::lerp(input[i], colored, amount);
    }
    return input;
}
} // namespace cyfrin
