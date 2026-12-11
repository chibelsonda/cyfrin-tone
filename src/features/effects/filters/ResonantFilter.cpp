#include "features/effects/filters/ResonantFilter.h"

namespace cyfrin
{
void ResonantFilter::prepare(double sampleRate) noexcept
{
    rate = sampleRate;
    stage.reset();
    for (auto* control : { &frequency, &damping, &low, &band, &high, &mix })
        setSpeed(*control, 14.0f, rate);
    configure(defaults(), true);
}

void ResonantFilter::configure(const Values& values, bool immediate) noexcept
{
    const auto target = param(values, Param::resonantFilterFrequency);
    if (immediate || target != previousFrequency)
    {
        previousFrequency = target;
        update(frequency, static_cast<float>(prewarpFrequency(rate, target)), immediate);
    }
    update(damping, 1.0f / param(values, Param::resonantFilterResonance), immediate);
    const auto taps = tapsFor(resonantMode(param(values, Param::resonantFilterMode)));
    update(low, static_cast<float>(taps.low), immediate);
    update(band, static_cast<float>(taps.band), immediate);
    update(high, static_cast<float>(taps.high), immediate);
    update(mix, param(values, Param::resonantFilterMix) * 0.01f, immediate);
}

Stereo ResonantFilter::process(Stereo input) noexcept
{
    const ResonantTaps taps { low.next(), band.next(), high.next() };
    const auto filtered = stage.process(input, frequency.next(), damping.next(), taps);
    const auto amount = mix.next();
    for (std::size_t channel = 0; channel < input.size(); ++channel)
        input[channel] = std::lerp(input[channel], filtered[channel], amount);
    return input;
}
} // namespace cyfrin
