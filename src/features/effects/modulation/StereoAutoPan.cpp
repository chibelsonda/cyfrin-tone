#include "features/effects/modulation/StereoAutoPan.h"

#include <cmath>

namespace cyfrin
{
void StereoAutoPan::prepare(double sampleRate) noexcept
{
    lfo.prepare(sampleRate);
    setSpeed(depth, 20.0f, sampleRate);
    setSpeed(shape, 20.0f, sampleRate);
}

void StereoAutoPan::configure(const Values& values, bool immediate) noexcept
{
    lfo.configure(param(values, Param::autoPanRate), 0.0f, immediate);
    update(depth, param(values, Param::autoPanDepth) * 0.01f, immediate);
    update(shape, param(values, Param::autoPanShape) * 0.02f, immediate);
}

Stereo StereoAutoPan::process(Stereo input) noexcept
{
    const auto modulation = lfo.next().front();
    const auto amount = depth.next();
    const auto contour = shape.next();
    if (amount == 0.0f)
        return input;

    const auto pan = std::clamp(amount * shapedLfoSample(modulation, contour), -1.0f, 1.0f);
    return { input[0] * std::sqrt(1.0f - pan), input[1] * std::sqrt(1.0f + pan) };
}
} // namespace cyfrin
