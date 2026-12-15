#include "features/effects/utility/AbyRouter.h"

#include <algorithm>
#include <cmath>

namespace cyfrin
{
void AbyRouter::prepare(double sampleRate) noexcept
{
    fadeSamples = static_cast<unsigned>(std::max(1.0, std::round(0.012 * sampleRate)));
    configure(AbyMode::both, true);
}

void AbyRouter::configure(AbyMode mode, bool immediate) noexcept
{
    if (immediate)
    {
        bWeight = mode == AbyMode::b ? 1.0f : 0.0f;
        blendWeight = mode == AbyMode::both ? 1.0f : 0.0f;
        remaining = 0;
    }
    else if (mode != selected)
        remaining = fadeSamples;

    selected = mode;
}

float AbyRouter::position(float blend) noexcept
{
    if (remaining != 0)
    {
        const auto step = 1.0f / static_cast<float>(remaining--);
        bWeight = std::lerp(bWeight, selected == AbyMode::b ? 1.0f : 0.0f, step);
        blendWeight = std::lerp(blendWeight, selected == AbyMode::both ? 1.0f : 0.0f, step);
    }
    return currentPosition(blend);
}

float AbyRouter::currentPosition(float blend) const noexcept
{
    return std::clamp(bWeight + blendWeight * blend, 0.0f, 1.0f);
}
} // namespace cyfrin
