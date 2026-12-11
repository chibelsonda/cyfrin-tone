#pragma once

#include "core/dsp/DspPrimitives.h"

#include <cmath>
#include <numbers>

namespace cyfrin
{
class StereoLfo
{
public:
    void prepare(double sampleRate, float speedRampMilliseconds = 20.0f) noexcept
    {
        phase = 0;
        inverseRate = 1.0 / sampleRate;
        setSpeed(speed, speedRampMilliseconds, sampleRate);
        setSpeed(width, 20.0f, sampleRate);
    }

    void configure(float hertz, float widthPercent, bool immediate) noexcept
    {
        update(speed, hertz, immediate);
        update(width, widthPercent * (std::numbers::pi_v<float> / 200.0f), immediate);
    }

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
