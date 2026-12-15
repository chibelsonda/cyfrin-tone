#pragma once

#include "core/dsp/DspPrimitives.h"

#include <cmath>
#include <numbers>

namespace cyfrin
{
// Shape runs from sine through triangle to softened square over [0, 2].
inline float shapedLfoSample(float sine, float shape) noexcept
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

/// Shared sine oscillator with smoothed speed and inter-channel phase separation.
class StereoLfo
{
public:
    /// Reset the phase and derive smoothing and phase-increment scales from the rate in Hz and ramp time in ms.
    void prepare(double sampleRate, float speedRampMilliseconds = 20.0f) noexcept
    {
        phase = 0;
        inverseRate = 1.0 / sampleRate;
        setSpeed(speed, speedRampMilliseconds, sampleRate);
        setSpeed(width, 20.0f, sampleRate);
    }

    /// Set frequency in Hz and width in percent. Width maps to the phase difference between voices.
    void configure(float hertz, float widthPercent, bool immediate) noexcept
    {
        update(speed, hertz, immediate);
        update(width, widthPercent * (std::numbers::pi_v<float> / 200.0f), immediate);
    }

    /// Return the two sine values in [-1, 1] and advance the shared phase once.
    Stereo next() noexcept
    {
        const auto angle = phase * (2.0 * std::numbers::pi);
        const auto offset = width.next();
        phase += static_cast<double>(speed.next()) * inverseRate;
        if (phase >= 1.0)
            phase -= 1.0;
        return { static_cast<float>(std::sin(angle - offset)), static_cast<float>(std::sin(angle + offset)) };
    }

private:
    Smoother speed, width;
    double phase = 0;
    double inverseRate = 1.0 / 48000.0;
};
} // namespace cyfrin
