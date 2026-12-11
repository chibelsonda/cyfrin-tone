#include "features/effects/delay/ShimmerDelay.h"

#include "core/dsp/TailMix.h"
#include "features/effects/delay/DelayTiming.h"

namespace cyfrin
{
void ShimmerDelay::prepare(double sampleRate)
{
    samplesPerMillisecond = static_cast<float>(sampleRate / 1000.0);
    delay.prepare(samplesPerMillisecond, 450.0f, 2000.0f);
    pitch.prepare(sampleRate);
    reset();

    feedbackCoefficient = lowpassCoefficient(5600.0f, sampleRate);
    for (auto* control : { &feedback, &shimmer, &mix })
        setSpeed(*control, 20.0f, sampleRate);
}

void ShimmerDelay::reset() noexcept
{
    delay.reset();
    pitch.reset();
    feedbackLow = {};
}

void ShimmerDelay::configure(const Values& values, double bpm, bool immediate) noexcept
{
    delay.setTarget(delayMilliseconds(values, shimmerDelayTiming, bpm) * samplesPerMillisecond, immediate);
    update(feedback, param(values, Param::shimmerFeedback) * 0.01f, immediate);
    update(shimmer, param(values, Param::shimmerAmount) * 0.01f, immediate);
    update(mix, param(values, Param::shimmerMix) * 0.01f, immediate);
}

Stereo ShimmerDelay::process(Stereo input, float sendGain) noexcept
{
    auto echoes = delay.read({});
    const auto octave = pitch.process(echoes);
    const auto regeneration = feedback.next();
    const auto amount = shimmer.next();
    Stereo write;
    for (std::size_t channel = 0; channel < write.size(); ++channel)
    {
        write[channel] = input[channel] * sendGain
            + regeneration * feedbackLow[channel].process(echoes[channel], feedbackCoefficient);
        echoes[channel] = std::lerp(echoes[channel], octave[channel], amount);
    }
    delay.push(write);
    return mixWithTail(input, echoes, mix.next(), sendGain);
}
} // namespace cyfrin
