#include "features/effects/modulation/StereoTremolo.h"

namespace cyfrin
{
void StereoTremolo::prepare(double sampleRate) noexcept
{
    lfo.prepare(sampleRate);
    setSpeed(depth, 20.0f, sampleRate);
    setSpeed(shape, 20.0f, sampleRate);
}

void StereoTremolo::configure(const Values& values, bool immediate) noexcept
{
    lfo.configure(param(values, Param::tremoloRate), param(values, Param::tremoloWidth), immediate);
    update(depth, param(values, Param::tremoloDepth) * 0.01f, immediate);
    update(shape, param(values, Param::tremoloShape) * 0.02f, immediate);
}

Stereo StereoTremolo::process(Stereo input) noexcept
{
    const auto modulation = lfo.next();
    const auto amount = depth.next();
    const auto contour = shape.next();
    if (amount == 0.0f)
        return input;

    for (std::size_t i = 0; i < input.size(); ++i)
    {
        const auto envelope = 0.5f + 0.5f * shapedLfoSample(modulation[i], contour);
        input[i] *= std::lerp(1.0f, envelope, amount);
    }
    return input;
}
} // namespace cyfrin
