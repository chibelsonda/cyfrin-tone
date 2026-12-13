#include "features/effects/delay/DigitalDelay.h"

#include "core/audio/Tempo.h"
#include "core/dsp/TailMix.h"
#include "features/effects/delay/DelayTiming.h"

namespace cyfrin
{
namespace
{
constexpr auto maximumSweepMilliseconds = 1.6f;
// Cubic interpolation can have an absolute weight sum of 1.25.
constexpr auto maximumFeedback = 0.78f;
} // namespace

void DigitalDelay::prepare(double sampleRate)
{
    rate = sampleRate;
    samplesPerMillisecond = static_cast<float>(rate / 1000.0);
    const auto& time = parameters[index(Param::digitalDelayTime)];
    const auto longestDelay = std::max(time.maximum, static_cast<float>(60000.0 / minimumTempo));
    delay.prepare(samplesPerMillisecond, time.initial, longestDelay + maximumSweepMilliseconds);
    reset();
    motion.prepare(rate);
    motion.configure(0.36f, 100.0f, true);
    for (auto* control : { &feedback, &damping, &depth, &mix })
        setSpeed(*control, 20.0f, rate);
    configure(defaults(), defaultTempo, true);
}

void DigitalDelay::reset() noexcept
{
    delay.reset();
    feedbackFilters = {};
}

void DigitalDelay::configure(const Values& values, double bpm, bool immediate) noexcept
{
    delay.setTarget(delayMilliseconds(values, digitalDelayTiming, bpm) * samplesPerMillisecond, immediate);
    update(feedback, std::clamp(param(values, Param::digitalDelayFeedback) * 0.01f, 0.0f, maximumFeedback), immediate);
    const auto cutoff = std::min(param(values, Param::digitalDelayDamping), static_cast<float>(rate * 0.45));
    update(damping, lowpassCoefficient(cutoff, rate), immediate);
    update(depth, param(values, Param::digitalDelayModulation) * (0.01f * maximumSweepMilliseconds * samplesPerMillisecond),
           immediate);
    update(mix, param(values, Param::digitalDelayMix) * 0.01f, immediate);
}

Stereo DigitalDelay::process(Stereo input, float sendGain) noexcept
{
    const auto lfo = motion.next();
    const auto sweep = depth.next();
    const auto taps = delay.read({ sweep * lfo[0], sweep * lfo[1] });
    const auto regeneration = feedback.next();
    const auto coefficient = damping.next();
    Stereo write;
    // Filter only the repeats fed back into each channel's delay line.
    for (std::size_t channel = 0; channel < write.size(); ++channel)
        write[channel] = input[channel] * sendGain + regeneration * feedbackFilters[channel].process(taps[channel], coefficient);
    delay.push(write);
    return mixWithTail(input, taps, mix.next(), sendGain);
}
} // namespace cyfrin
