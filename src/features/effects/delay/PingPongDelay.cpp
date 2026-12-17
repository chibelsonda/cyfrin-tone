#include "features/effects/delay/PingPongDelay.h"

#include "core/audio/Tempo.h"
#include "core/dsp/TailMix.h"
#include "features/effects/delay/DelayTiming.h"

namespace cyfrin
{
void PingPongDelay::prepare(double sampleRate)
{
    samplesPerMillisecond = static_cast<float>(sampleRate / 1000.0);
    reset();
    // Reserve both taps at the longest supported division and slowest tempo.
    constexpr auto longestPair = 2.0f * pingPongDottedQuarterDivision.beats * static_cast<float>(60000.0 / minimumTempo);
    delay.prepare(samplesPerMillisecond, 365.0f, longestPair);
    feedbackCoefficient = lowpassCoefficient(6400.0f, sampleRate);
    pairedSendCoefficient = lowpassCoefficient(3700.0f, sampleRate);
    for (auto* control : { &feedback, &startSide, &pairAmount, &mix })
        setSpeed(*control, 20.0f, sampleRate);
}

void PingPongDelay::reset() noexcept
{
    delay.reset();
    feedbackLow = {};
    pairedSendLow = {};
}

void PingPongDelay::configure(const Values& values, double bpm, bool immediate) noexcept
{
    delay.setTarget(delayMilliseconds(values, pingPongTiming, bpm) * samplesPerMillisecond, immediate);
    update(feedback, param(values, Param::pingPongFeedback) * 0.01f, immediate);
    update(startSide, param(values, Param::pingPongStart) > 0.5f ? 1.0f : 0.0f, immediate);
    update(pairAmount, param(values, Param::pingPongPairs) > 0.5f ? 1.0f : 0.0f, immediate);
    update(mix, param(values, Param::pingPongMix) * 0.01f, immediate);
}

Stereo PingPongDelay::process(Stereo input, float sendGain) noexcept
{
    const auto paired = pairAmount.next();
    const auto taps = paired > 0.0f ? delay.readTaps(std::array { 1.0f, 2.0f })
                                    : std::array { delay.read({}), Stereo {} };
    const auto& first = taps[0];
    const auto& second = taps[1];
    const auto regeneration = feedback.next();
    const auto send = 0.5f * (input[0] + input[1]) * sendGain;
    const auto coloured = std::lerp(send, pairedSendLow.process(send, pairedSendCoefficient), paired);
    const auto rightSend = coloured * startSide.next();
    const auto leftSend = coloured - rightSend;
    // Normal mode regenerates the opposite line after one interval. Paired mode
    // regenerates the same line after two intervals and swaps the second output tap.
    delay.push({ leftSend + regeneration * feedbackLow[1].process(std::lerp(first[1], second[0], paired), feedbackCoefficient),
                 rightSend + regeneration * feedbackLow[0].process(std::lerp(first[0], second[1], paired), feedbackCoefficient) });
    const auto blend = mix.next();
    return mixWithTail(input, { first[0] + paired * second[1], first[1] + paired * second[0] }, blend, sendGain);
}
} // namespace cyfrin
