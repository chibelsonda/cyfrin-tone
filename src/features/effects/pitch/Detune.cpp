#include "features/effects/pitch/Detune.h"

#include <cmath>

namespace cyfrin
{
void Detune::prepare(double sampleRate)
{
    constexpr double maximumAgeStep = 0.018; // The full 30-cent range.
    const auto cutoff = std::min(15500.0f, static_cast<float>(sampleRate * 0.32));
    lower.prepare(sampleRate, maximumAgeStep, cutoff);
    upper.prepare(sampleRate, maximumAgeStep, cutoff);
    setSpeed(width, 18.0f, sampleRate);
    setSpeed(mix, 14.0f, sampleRate);
    configure(defaults(), true);
}

void Detune::configure(const Values& values, bool immediate) noexcept
{
    const auto ratio = std::exp2(static_cast<double>(param(values, Param::detuneCents)) / 1200.0);
    lower.configure(1.0 / ratio, immediate);
    upper.configure(ratio, immediate);
    update(width, param(values, Param::detuneWidth) * 0.01f, immediate);
    update(mix, param(values, Param::detuneMix) * 0.01f, immediate);
}

Stereo Detune::process(Stereo input) noexcept
{
    const auto low = lower.process(input);
    const auto high = upper.process(input);
    const auto spread = width.next();
    const auto amount = mix.next();
    // Pan only the detuned voices. Preserve the source channels and their dry signal.
    const auto left = std::lerp(0.5f * (low[0] + high[0]), low[0], spread);
    const auto right = std::lerp(0.5f * (low[1] + high[1]), high[1], spread);
    return { std::lerp(input[0], left, amount), std::lerp(input[1], right, amount) };
}
} // namespace cyfrin
