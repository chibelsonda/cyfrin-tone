#include "features/effects/utility/StereoBalance.h"

namespace cyfrin
{
void StereoBalance::prepare(double sampleRate) noexcept
{
    // Limit the slew to a 12 ms sweep across the entire balance range.
    step = static_cast<float>(2.0 / (0.012 * sampleRate));
    configure(defaults(), true);
}

void StereoBalance::configure(const Values& values, bool immediate) noexcept
{
    target = param(values, Param::stereoBalancePosition) * 0.01f;
    if (immediate)
        current = target;
}

Stereo StereoBalance::process(Stereo input, bool stereoOutput) noexcept
{
    current = std::clamp(target, current - step, current + step);
    return stereoOutput ? applyStereoBalance(input, current) : input;
}
} // namespace cyfrin
