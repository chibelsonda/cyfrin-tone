#include "features/effects/delay/StereoEcho.h"

#include "core/dsp/TailMix.h"
#include "features/effects/delay/DelayTiming.h"

namespace cyfrin
{
void StereoEcho::prepare(double sampleRate)
{
    rate = sampleRate;
    reset();
    lowCoefficient = lowpassCoefficient(205, rate);
    highCoefficient = lowpassCoefficient(4400, rate);
    for (auto& line : lines)
        line.prepare(static_cast<std::size_t>(rate * 2.7) + 8);
    setSpeed(time, 120, rate);
    setSpeed(feedback, 18, rate);
    setSpeed(mix, 15, rate);
}
void StereoEcho::reset() noexcept
{
    for (auto& line : lines)
        line.reset();
    feedbackLow = feedbackHigh = {};
    time.setImmediate(time.target);
}
void StereoEcho::configure(const Values& values, double bpm, bool immediate) noexcept
{
    const auto milliseconds = delayMilliseconds(values, stereoEchoTiming, bpm);
    update(time, milliseconds * 0.001f * static_cast<float>(rate), immediate);
    update(feedback, param(values, Param::delayFeedback) * 0.01f, immediate);
    update(mix, param(values, Param::delayMix) * 0.01f, immediate);
}
Stereo StereoEcho::process(Stereo samples, float sendGain) noexcept
{
    const auto currentTime = time.next();
    const auto amount = feedback.next();
    const auto blend = mix.next();
    const Stereo echo { lines[0].read(currentTime), lines[1].read(currentTime * 1.17f) };
    Stereo color {};
    for (std::size_t channel = 0; channel < samples.size(); ++channel)
        color[channel] = feedbackHigh[channel].process(echo[channel] - feedbackLow[channel].process(echo[channel], lowCoefficient),
                                                       highCoefficient);
    lines[0].push(samples[0] * sendGain + amount * (0.72f * color[0] + 0.28f * color[1]));
    lines[1].push(samples[1] * sendGain + amount * (0.72f * color[1] + 0.28f * color[0]));
    return mixWithTail(samples, echo, blend, sendGain);
}
} // namespace cyfrin
