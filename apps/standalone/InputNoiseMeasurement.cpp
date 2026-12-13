#include "apps/standalone/InputNoiseMeasurement.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cyfrin
{
void InputNoiseMeasurement::setSampleRate(double sampleRate) noexcept
{
    interrupt();
    const auto valid = std::isfinite(sampleRate) && sampleRate >= 1.0
        && sampleRate <= std::numeric_limits<int>::max() / durationSeconds;
    totalFrames = valid ? static_cast<int>(std::lround(sampleRate * durationSeconds)) : 0;
}

void InputNoiseMeasurement::start() noexcept
{
    if (totalFrames == 0)
    {
        finish(State::invalid);
        return;
    }

    remaining = totalFrames;
    sum = squares = 0.0;
    result = { State::measuring, 0.0 };
}

void InputNoiseMeasurement::process(const float* input, int frames) noexcept
{
    if (remaining == 0 || frames <= 0)
        return;
    if (input == nullptr)
    {
        finish(State::interrupted);
        return;
    }

    const auto count = std::min(remaining, frames);
    for (int i = 0; i < count; ++i)
    {
        const auto value = static_cast<double>(input[i]);
        if (!std::isfinite(value))
        {
            finish(State::invalid);
            return;
        }
        if (std::abs(value) >= 1.0)
        {
            finish(State::clipped);
            return;
        }
        sum += value;
        squares += value * value;
    }

    remaining -= count;
    if (remaining == 0)
    {
        const auto mean = sum / totalFrames;
        const auto variance = std::max(0.0, squares / totalFrames - mean * mean);
        result = { State::complete, std::sqrt(variance) };
    }
}

void InputNoiseMeasurement::interrupt() noexcept
{
    if (result.state == State::measuring)
        finish(State::interrupted);
    else if (result.state == State::complete)
        finish(State::idle);
}

void InputNoiseMeasurement::cancel() noexcept
{
    finish(State::idle);
}

void InputNoiseMeasurement::finish(State state) noexcept
{
    remaining = 0;
    result = { state, 0.0 };
}
} // namespace cyfrin
