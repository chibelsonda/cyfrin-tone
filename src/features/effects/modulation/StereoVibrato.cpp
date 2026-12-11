#include "features/effects/modulation/StereoVibrato.h"

namespace cyfrin
{
namespace
{
constexpr float centerMilliseconds = 4.0f;
constexpr float excursionMilliseconds = 2.5f;
} // namespace

void StereoVibrato::prepare(double sampleRate)
{
    samplesPerMillisecond = static_cast<float>(sampleRate / 1000.0);
    lfo.prepare(sampleRate);
    setSpeed(depth, 20.0f, sampleRate);
    const auto capacity = static_cast<std::size_t>((centerMilliseconds + excursionMilliseconds) * samplesPerMillisecond) + 4;
    for (auto& line : lines)
        line.prepare(capacity);
}

void StereoVibrato::configure(const Values& values, bool immediate) noexcept
{
    lfo.configure(param(values, Param::vibratoRate), param(values, Param::vibratoWidth), immediate);
    update(depth, param(values, Param::vibratoDepth) * (excursionMilliseconds / 100.0f), immediate);
}

Stereo StereoVibrato::process(Stereo input) noexcept
{
    const auto modulation = lfo.next();
    const auto excursion = depth.next();
    for (std::size_t i = 0; i < input.size(); ++i)
    {
        const auto delay = (centerMilliseconds + excursion * modulation[i]) * samplesPerMillisecond;
        const auto wet = lines[i].readCubic(delay);
        lines[i].push(input[i]);
        input[i] = wet;
    }
    return input;
}
} // namespace cyfrin
