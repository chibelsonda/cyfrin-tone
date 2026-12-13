#include "features/effects/utility/StereoWidth.h"

namespace cyfrin
{
void StereoWidth::prepare(double sampleRate) noexcept
{
    setSpeed(adjustment, 12.0f, sampleRate);
    configure(defaults(), true);
}

void StereoWidth::configure(const Values& values, bool immediate) noexcept
{
    update(adjustment, (param(values, Param::stereoWidthAmount) - 100.0f) * 0.01f, immediate);
}

Stereo StereoWidth::process(Stereo input) noexcept
{
    const auto difference = adjustment.next();
    if (difference == 0.0f)
        return input;

    const auto mid = 0.5f * (input[0] + input[1]);
    const auto side = 0.5f * (input[0] - input[1]) * (1.0f + difference);
    return { mid + side, mid - side };
}
} // namespace cyfrin
