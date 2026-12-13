#include "features/effects/modulation/AnalogChorus.h"

#include <cmath>

namespace cyfrin
{
namespace
{
constexpr float centerMilliseconds = 8.0f;
constexpr float excursionMilliseconds = 3.0f;
constexpr float delayDrive = 1.25f;
} // namespace

void AnalogChorus::prepare(double sampleRate)
{
    rate = sampleRate;
    samplesPerMillisecond = static_cast<float>(rate / 1000.0);
    inputFilter = {};
    recoveryFilter = {};
    inputCoefficient = lowpassCoefficient(6200.0f, rate);
    lfo.prepare(rate);
    const auto capacity = static_cast<std::size_t>(std::ceil(
        (centerMilliseconds + excursionMilliseconds) * samplesPerMillisecond)) + 4;
    for (auto& line : lines)
        line.prepare(capacity);
    for (auto* control : { &depth, &tone, &mix })
        setSpeed(*control, 20.0f, rate);
    configure(defaults(), true);
}

void AnalogChorus::configure(const Values& values, bool immediate) noexcept
{
    lfo.configure(param(values, Param::analogChorusRate), 0.0f, immediate);
    update(depth, param(values, Param::analogChorusDepth) * (excursionMilliseconds / 100.0f), immediate);
    const auto cutoff = 1800.0f * std::pow(3.0f, param(values, Param::analogChorusTone) * 0.01f);
    update(tone, lowpassCoefficient(cutoff, rate), immediate);
    update(mix, param(values, Param::analogChorusMix) * 0.01f, immediate);
}

Stereo AnalogChorus::process(Stereo input) noexcept
{
    // Both channels follow one rounded triangle sweep with independent audio paths.
    const auto sine = lfo.next().front();
    const auto sweep = sine * (0.60f + 0.40f * sine * sine);
    const auto delay = (centerMilliseconds + depth.next() * sweep) * samplesPerMillisecond;
    const auto recoveryCoefficient = tone.next();
    const auto amount = mix.next();
    for (std::size_t channel = 0; channel < input.size(); ++channel)
    {
        auto& line = lines[channel];
        const auto delayed = line.readCubic(delay);
        // Band-limit the delay input and round off peaks before the delayed signal is filtered again.
        const auto filtered = inputFilter[channel].process(input[channel], inputCoefficient);
        line.push(saturate(filtered * delayDrive) / delayDrive);
        const auto wet = recoveryFilter[channel].process(delayed, recoveryCoefficient);
        input[channel] = std::lerp(input[channel], wet, amount);
    }
    return input;
}
} // namespace cyfrin
