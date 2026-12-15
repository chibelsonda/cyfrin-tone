#include "features/effects/delay/DuckingDelay.h"

#include "core/dsp/TailMix.h"
#include "features/effects/delay/DelayTiming.h"

#include <algorithm>
#include <cmath>

namespace cyfrin
{
void DuckingDelay::prepare(double sampleRate)
{
    rate = sampleRate;
    samplesPerMillisecond = static_cast<float>(rate / 1000.0);
    delay.prepare(samplesPerMillisecond, 410.0f, 2000.0f);
    reset();
    attack = timeCoefficient(5.0f, rate);
    release = timeCoefficient(230.0f, rate);
    feedbackCoefficient = lowpassCoefficient(5600.0f, rate);
    for (auto* control : { &feedback, &duck, &mix })
        setSpeed(*control, 20.0f, rate);
}

void DuckingDelay::reset() noexcept
{
    delay.reset();
    feedbackLow = {};
    envelope = {};
}

void DuckingDelay::configure(const Values& values, double bpm, bool immediate) noexcept
{
    delay.setTarget(delayMilliseconds(values, duckingTiming, bpm) * samplesPerMillisecond, immediate);
    update(feedback, param(values, Param::duckingFeedback) * 0.01f, immediate);
    update(duck, param(values, Param::duckingAmount) * 0.01f, immediate);
    release = timeCoefficient(param(values, Param::duckingRelease), rate);
    update(mix, param(values, Param::duckingMix) * 0.01f, immediate);
}

Stereo DuckingDelay::process(Stereo input, float sendGain) noexcept
{
    const auto peak = std::max(std::abs(input[0]), std::abs(input[1])) * sendGain;
    const auto level = envelope.process(peak, peak > envelope.value ? attack : release);
    // The detector knee is in linear amplitude. Dividing by level plus the knee gives a bounded attenuation curve that approaches its maximum only at higher levels.
    constexpr float detectorKnee = 0.04f;
    const auto duckGain = 1.0f - 0.97f * duck.next() * (level / (level + detectorKnee));

    auto echoes = delay.read({});
    const auto regeneration = feedback.next();
    Stereo write;
    for (std::size_t channel = 0; channel < write.size(); ++channel)
    {
        const auto loop = feedbackLow[channel].process(echoes[channel], feedbackCoefficient);
        write[channel] = input[channel] * sendGain + regeneration * loop;
        // Duck the return after the feedback tap so it can swell back after the note.
        echoes[channel] *= duckGain;
    }
    delay.push(write);
    return mixWithTail(input, echoes, mix.next(), sendGain);
}
} // namespace cyfrin
