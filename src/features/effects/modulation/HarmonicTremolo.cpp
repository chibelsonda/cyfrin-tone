#include "features/effects/modulation/HarmonicTremolo.h"

#include <cmath>
#include <numbers>

namespace cyfrin
{
void HarmonicTremolo::prepare(double sampleRate) noexcept
{
    lfo.prepare(sampleRate);
    integrators = {};
    prewarpScale = std::numbers::pi / sampleRate;
    setSpeed(depth, 20.0f, sampleRate);
    setSpeed(crossover, 35.0f, sampleRate);
}

void HarmonicTremolo::configure(const Values& values, bool immediate) noexcept
{
    lfo.configure(param(values, Param::harmonicTremoloRate), param(values, Param::harmonicTremoloWidth), immediate);
    update(depth, param(values, Param::harmonicTremoloDepth) * 0.005f, immediate);
    const auto pole = std::tan(prewarpScale * param(values, Param::harmonicTremoloCrossover));
    update(crossover, static_cast<float>(pole / (1.0 + pole)), immediate);
}

Stereo HarmonicTremolo::process(Stereo input) noexcept
{
    const auto modulation = lfo.next();
    const auto amount = depth.next();
    const auto coefficient = crossover.next();
    const auto centerGain = 1.0f - amount;
    for (std::size_t i = 0; i < input.size(); ++i)
    {
        const auto change = coefficient * (input[i] - integrators[i]);
        const auto low = integrators[i] + change;
        integrators[i] = keepNormal(low + change);
        const auto high = input[i] - low;

        // The complementary bands add to the input. Modulate each band in opposite phase.
        input[i] = centerGain * input[i] + (amount * modulation[i]) * (low - high);
    }
    return input;
}
} // namespace cyfrin
