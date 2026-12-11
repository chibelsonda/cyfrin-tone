#include "features/effects/filters/Wah.h"

namespace cyfrin
{
void Wah::prepare(double sampleRate) noexcept
{
    rate = sampleRate;
    resonator.reset();
    setSpeed(frequency, 10.0f, rate);
    configure(defaults(), true);
}

void Wah::configure(const Values& values, bool immediate) noexcept
{
    const auto position = param(values, Param::wahPosition);
    if (immediate || position != previousPosition)
    {
        previousPosition = position;
        update(frequency, static_cast<float>(WahResponse::design(rate, position).warpedCentre), immediate);
    }
}

Stereo Wah::process(Stereo input) noexcept
{
    return resonator.process(input, static_cast<double>(frequency.next()));
}
} // namespace cyfrin
