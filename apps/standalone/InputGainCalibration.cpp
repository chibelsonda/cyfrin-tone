#include "apps/standalone/InputGainCalibration.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cyfrin
{
void InputGainCalibration::setSampleRate(double sampleRate) noexcept
{
    // A channel change can restart the device at the same rate. The old reading still expires.
    interrupt();
    const auto valid = std::isfinite(sampleRate) && sampleRate >= 1.0
        && sampleRate <= std::numeric_limits<int>::max() / durationSeconds;
    totalFrames = valid ? static_cast<int>(std::lround(sampleRate * durationSeconds)) : 0;
}

void InputGainCalibration::start() noexcept
{
    remaining = totalFrames;
    minSample = std::numeric_limits<float>::max();
    maxSample = std::numeric_limits<float>::lowest();
    result = { remaining > 0 ? State::measuring : State::invalid, 0.0f };
}

void InputGainCalibration::process(const float* input, int frames) noexcept
{
    if (remaining == 0 || frames <= 0)
        return;
    if (input == nullptr)
    {
        interrupt();
        return;
    }

    const auto count = std::min(frames, remaining);
    for (int i = 0; i < count; ++i)
    {
        const auto sample = input[i];
        if (!std::isfinite(sample))
        {
            remaining = 0;
            result = { State::invalid, 0.0f };
            return;
        }
        minSample = std::min(minSample, sample);
        maxSample = std::max(maxSample, sample);
    }

    remaining -= count;
    if (remaining > 0)
        return;

    constexpr float hotPeak = 0.89125094f; // -1 dBFS leaves room below the converter rail.
    constexpr float minSignalSwing = 0.01588656f; // Peak to peak for a -42 dBFS bipolar signal.
    const auto peak = std::max(-minSample, maxSample);
    auto state = State::complete;
    if (peak >= hotPeak)
        state = State::tooHot;
    else if (maxSample - minSample < minSignalSwing)
        state = State::tooQuiet;
    result = { state, peak };
}

void InputGainCalibration::interrupt() noexcept
{
    const auto state = result.state == State::measuring || result.state == State::interrupted
        ? State::interrupted : State::idle;
    cancel();
    result.state = state;
}

void InputGainCalibration::cancel() noexcept
{
    remaining = 0;
    result = {};
}
} // namespace cyfrin
