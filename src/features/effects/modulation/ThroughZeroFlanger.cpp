#include "features/effects/modulation/ThroughZeroFlanger.h"

#include <cmath>

namespace cyfrin
{
void ThroughZeroFlanger::prepare(double sampleRate)
{
    referenceSamples = referenceDelay(sampleRate);
    maximumSweep = static_cast<float>(sampleRate * 0.0016);
    const auto capacity = referenceSamples + static_cast<std::size_t>(std::ceil(maximumSweep)) + 4;
    for (auto& line : lines)
        line.prepare(capacity);
    lfo.prepare(sampleRate);
    setSpeed(depth, 20.0f, sampleRate);
    setSpeed(mix, 20.0f, sampleRate);
    configure(defaults(), true);
}

void ThroughZeroFlanger::reset() noexcept
{
    for (auto& line : lines)
        line.reset();
}

void ThroughZeroFlanger::configure(const Values& values, bool immediate) noexcept
{
    lfo.configure(param(values, Param::throughZeroFlangerRate), param(values, Param::throughZeroFlangerWidth), immediate);
    update(depth, param(values, Param::throughZeroFlangerDepth) * (0.01f * maximumSweep), immediate);
    update(mix, param(values, Param::throughZeroFlangerMix) * 0.01f, immediate);
}

// A delayed dry reference lets the moving wet tap pass to either side of it.
Stereo ThroughZeroFlanger::process(Stereo input, float enabled) noexcept
{
    const auto modulation = lfo.next();
    const auto excursion = depth.next();
    const auto amount = enabled * mix.next();
    for (std::size_t channel = 0; channel < input.size(); ++channel)
    {
        auto& line = lines[channel];
        const auto dry = line.readSample(referenceSamples);
        const auto delay = static_cast<float>(referenceSamples) + excursion * modulation[channel];
        const auto wet = line.readCubic(delay);
        line.push(input[channel]);
        // Inverting the sweep cancels the dry voice when both taps coincide at equal Mix.
        input[channel] = std::lerp(dry, -wet, amount);
    }
    return input;
}
} // namespace cyfrin
