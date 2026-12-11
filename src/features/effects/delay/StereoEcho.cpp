#include "features/effects/delay/StereoEcho.h"

#include <cmath>

namespace cyfrin
{
void StereoEcho::prepare(double sampleRate)
{
    rate = sampleRate;
    feedbackLow = {};
    feedbackHigh = {};
    lowCoefficient = lowpassCoefficient(205, rate);
    highCoefficient = lowpassCoefficient(4400, rate);
    for (auto& line : lines)
        line.prepare(static_cast<std::size_t>(rate * 2.7) + 8);
    setSpeed(time, 120, rate);
    setSpeed(feedback, 18, rate);
    setSpeed(mix, 15, rate);
}
void StereoEcho::configure(const Values& values, double bpm, bool immediate) noexcept
{
    constexpr std::array<float, 4> divisions { 1, 0.5f, 0.75f, 1.0f / 3.0f };
    const auto division = static_cast<std::size_t>(std::lround(param(values, Param::delayDivision)));
    const auto milliseconds = param(values, Param::delaySync) > 0.5f
        ? static_cast<float>(60000.0 / bpm) * divisions[division] : param(values, Param::delayTime);
    update(time, milliseconds * 0.001f * static_cast<float>(rate), immediate);
    update(feedback, param(values, Param::delayFeedback) * 0.01f, immediate);
    update(mix, param(values, Param::delayMix) * 0.01f, immediate);
}
Stereo StereoEcho::process(Stereo samples) noexcept
{
    const auto currentTime = time.next();
    const auto amount = feedback.next();
    const auto blend = mix.next();
    const Stereo echo { lines[0].read(currentTime), lines[1].read(currentTime * 1.17f) };
    Stereo color {};
    for (std::size_t channel = 0; channel < samples.size(); ++channel)
        color[channel] = feedbackHigh[channel].process(echo[channel] - feedbackLow[channel].process(echo[channel], lowCoefficient),
                                                       highCoefficient);
    lines[0].push(samples[0] + amount * (0.72f * color[0] + 0.28f * color[1]));
    lines[1].push(samples[1] + amount * (0.72f * color[1] + 0.28f * color[0]));
    return { std::lerp(samples[0], echo[0], blend), std::lerp(samples[1], echo[1], blend) };
}
} // namespace cyfrin
