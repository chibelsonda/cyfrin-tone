#include "features/effects/delay/BucketBrigadeDelay.h"

#include "features/effects/delay/DelayTiming.h"

#include <cmath>

namespace cyfrin
{
namespace
{
constexpr float maximumMilliseconds = 2000.0f;
constexpr float modulationMilliseconds = 2.4f;
constexpr float maximumFeedback = 0.75f;
} // namespace

void BucketBrigadeDelay::prepare(double sampleRate)
{
    rate = sampleRate;
    samplesPerMillisecond = static_cast<float>(rate / 1000.0);
    taps.prepare(samplesPerMillisecond, 310.0f, maximumMilliseconds + modulationMilliseconds);
    inputLow = outputLow = {};

    clock.prepare(rate);
    clock.configure(0.65f, 100.0f, true);
    for (auto* control : { &feedback, &modulation, &mix, &bandwidth })
        setSpeed(*control, 20.0f, rate);
}

void BucketBrigadeDelay::configure(const Values& values, double bpm, bool immediate) noexcept
{
    const auto milliseconds = delayMilliseconds(values, bucketBrigadeTiming, bpm);
    taps.setTarget(milliseconds * samplesPerMillisecond, immediate);
    // Slower clocks narrow the bandwidth of both the input and output filters.
    const auto cutoff = std::clamp(720000.0f / milliseconds, 800.0f, 6200.0f);
    update(bandwidth, lowpassCoefficient(cutoff, rate), immediate);
    update(feedback, std::min(maximumFeedback, param(values, Param::bbdFeedback) * 0.01f), immediate);
    update(modulation, param(values, Param::bbdModulation) * 0.01f * modulationMilliseconds * samplesPerMillisecond, immediate);
    update(mix, param(values, Param::bbdMix) * 0.01f, immediate);
}

Stereo BucketBrigadeDelay::process(Stereo input) noexcept
{
    const auto pitch = clock.next();
    const auto excursion = modulation.next();
    const auto echoes = taps.read({ excursion * pitch[0], excursion * pitch[1] });
    const auto regeneration = feedback.next();
    const auto coefficient = bandwidth.next();
    const auto blend = mix.next();
    Stereo recorded;
    for (std::size_t channel = 0; channel < input.size(); ++channel)
    {
        const auto echo = outputLow[channel].process(echoes[channel], coefficient);
        const auto drive = inputLow[channel].process(input[channel] + regeneration * echo, coefficient);
        recorded[channel] = 0.5f * saturate(2.0f * drive);
        input[channel] = std::lerp(input[channel], echo, blend);
    }
    taps.push(recorded);
    return input;
}
} // namespace cyfrin
