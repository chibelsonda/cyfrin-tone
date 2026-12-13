#include "features/effects/utility/PhaseInverter.h"

namespace cyfrin
{
void PhaseInverter::prepare(double sampleRate) noexcept
{
    // Slew from one polarity to the other over 5 ms.
    step = static_cast<float>(2.0 / (0.005 * sampleRate));
    configure(defaults(), true);
}

void PhaseInverter::configure(const Values& values, bool immediate) noexcept
{
    target = { param(values, Param::phaseInvertLeft) >= 0.5f ? -1.0f : 1.0f,
               param(values, Param::phaseInvertRight) >= 0.5f ? -1.0f : 1.0f };
    if (immediate)
        polarity = target;
}

Stereo PhaseInverter::process(Stereo input) noexcept
{
    for (std::size_t channel = 0; channel < input.size(); ++channel)
    {
        polarity[channel] += std::clamp(target[channel] - polarity[channel], -step, step);
        input[channel] *= polarity[channel];
    }
    return input;
}
} // namespace cyfrin
