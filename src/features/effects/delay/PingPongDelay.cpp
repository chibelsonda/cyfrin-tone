#include "features/effects/delay/PingPongDelay.h"

#include "core/dsp/TailMix.h"
#include "features/effects/delay/DelayTiming.h"

namespace cyfrin
{
void PingPongDelay::prepare(double sampleRate)
{
    samplesPerMillisecond = static_cast<float>(sampleRate / 1000.0);
    reset();
    delay.prepare(samplesPerMillisecond, 365.0f, 2000.0f);
    feedbackCoefficient = lowpassCoefficient(6400.0f, sampleRate);
    for (auto* control : { &feedback, &startSide, &mix })
        setSpeed(*control, 20.0f, sampleRate);
}

void PingPongDelay::reset() noexcept
{
    delay.reset();
    feedbackLow = {};
}

void PingPongDelay::configure(const Values& values, double bpm, bool immediate) noexcept
{
    delay.setTarget(delayMilliseconds(values, pingPongTiming, bpm) * samplesPerMillisecond, immediate);
    update(feedback, param(values, Param::pingPongFeedback) * 0.01f, immediate);
    update(startSide, param(values, Param::pingPongStart) > 0.5f ? 1.0f : 0.0f, immediate);
    update(mix, param(values, Param::pingPongMix) * 0.01f, immediate);
}

Stereo PingPongDelay::process(Stereo input, float sendGain) noexcept
{
    const auto taps = delay.read({});
    const auto regeneration = feedback.next();
    const auto send = 0.5f * (input[0] + input[1]) * sendGain;
    const auto rightSend = send * startSide.next();
    const auto leftSend = send - rightSend;
    // The return goes into the opposite line, so each repeat changes sides.
    delay.push({ leftSend + regeneration * feedbackLow[1].process(taps[1], feedbackCoefficient),
                 rightSend + regeneration * feedbackLow[0].process(taps[0], feedbackCoefficient) });
    const auto blend = mix.next();
    return mixWithTail(input, taps, blend, sendGain);
}
} // namespace cyfrin
