#include "features/effects/modulation/StereoTremolo.h"

#include <cmath>
#include <numbers>

namespace cyfrin
{
namespace
{
float waveform(float sine, float shape) noexcept
{
    if (shape == 0.0f)
        return sine;
    const auto triangle = std::asin(sine) * (2.0f * std::numbers::inv_pi_v<float>);
    if (shape <= 1.0f)
        return std::lerp(sine, triangle, shape);

    // Smoothstep reaches the square wave's plateaus with a continuous slope.
    const auto transition = std::clamp(sine * 4.0f, -1.0f, 1.0f);
    const auto square = transition * (1.5f - 0.5f * transition * transition);
    return std::lerp(triangle, square, shape - 1.0f);
}
} // namespace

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
        const auto envelope = 0.5f + 0.5f * waveform(modulation[i], contour);
        input[i] *= std::lerp(1.0f, envelope, amount);
    }
    return input;
}
} // namespace cyfrin
