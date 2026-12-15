#include "features/effects/delay/ModulatedDelay.h"

#include "core/dsp/TailMix.h"
#include "features/effects/delay/DelayTiming.h"

namespace cyfrin
{
namespace
{
constexpr float maximumSweepMilliseconds = 6.0f;
}

void ModulatedDelay::prepare(double sampleRate)
{
    samplesPerMillisecond = static_cast<float>(sampleRate / 1000.0);
    delay.prepare(samplesPerMillisecond, 360.0f, 2000.0f + maximumSweepMilliseconds);
    motion.prepare(sampleRate);
    motion.configure(0.85f, 100.0f, true);
    feedbackLow = {};
    feedbackCoefficient = lowpassCoefficient(6500.0f, sampleRate);
    for (auto* control : { &feedback, &depth, &mix })
        setSpeed(*control, 20.0f, sampleRate);
}

void ModulatedDelay::reset() noexcept
{
    delay.reset();
    feedbackLow = {};
}

void ModulatedDelay::configure(const Values& values, double bpm, bool immediate) noexcept
{
    delay.setTarget(delayMilliseconds(values, modulatedDelayTiming, bpm) * samplesPerMillisecond, immediate);
    motion.configure(param(values, Param::modDelayRate), 100.0f, immediate);
    update(depth, param(values, Param::modDelayDepth) * 0.01f * maximumSweepMilliseconds * samplesPerMillisecond, immediate);
    update(feedback, param(values, Param::modDelayFeedback) * 0.01f, immediate);
    update(mix, param(values, Param::modDelayMix) * 0.01f, immediate);
}

Stereo ModulatedDelay::process(Stereo input, float sendGain) noexcept
{
    const auto lfo = motion.next();
    // The sweep depth is measured in samples. Both moving reads share the same base-tap transition, so changing tempo does not restart the LFO.
    const auto excursion = depth.next();
    const auto echoes = delay.read({ excursion * lfo[0], excursion * lfo[1] });
    const auto regeneration = feedback.next();
    Stereo write;
    for (std::size_t channel = 0; channel < write.size(); ++channel)
        write[channel] = input[channel] * sendGain
            + regeneration * feedbackLow[channel].process(echoes[channel], feedbackCoefficient);
    delay.push(write);
    return mixWithTail(input, echoes, mix.next(), sendGain);
}
} // namespace cyfrin
