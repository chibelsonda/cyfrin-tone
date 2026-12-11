#include "features/effects/delay/ReverseDelay.h"

#include "core/dsp/TailMix.h"
#include "features/effects/delay/DelayTiming.h"

namespace cyfrin
{
void ReverseDelay::prepare(double sampleRate)
{
    rate = sampleRate;
    reverse.prepare(rate, 440.0f, 2000.0f);
    feedbackLow = {};
    for (auto* control : { &feedback, &tone, &mix })
        setSpeed(*control, 20.0f, rate);
}

void ReverseDelay::reset() noexcept
{
    reverse.reset();
    feedbackLow = {};
}

void ReverseDelay::configure(const Values& values, double bpm, bool immediate) noexcept
{
    reverse.configure(delayMilliseconds(values, reverseDelayTiming, bpm), immediate);
    update(feedback, param(values, Param::reverseFeedback) * 0.01f, immediate);
    update(tone, lowpassCoefficient(param(values, Param::reverseTone), rate), immediate);
    update(mix, param(values, Param::reverseMix) * 0.01f, immediate);
}

Stereo ReverseDelay::process(Stereo input, float sendGain) noexcept
{
    const auto echoes = reverse.read();
    const auto regeneration = feedback.next();
    const auto coefficient = tone.next();
    Stereo write;
    for (std::size_t channel = 0; channel < input.size(); ++channel)
    {
        const auto loop = feedbackLow[channel].process(echoes[channel], coefficient);
        write[channel] = input[channel] * sendGain + regeneration * loop;
    }
    reverse.push(write);
    return mixWithTail(input, echoes, mix.next(), sendGain);
}
} // namespace cyfrin
