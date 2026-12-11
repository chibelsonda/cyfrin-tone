#include "core/dsp/ReverseWindow.h"

#include <cmath>

namespace cyfrin
{
void ReverseWindow::prepare(double sampleRate, float initialMilliseconds, float maximumMilliseconds)
{
    rate = sampleRate;
    fadeStep = static_cast<float>(1.0 / (0.040 * rate));
    targetLength = halfLength(initialMilliseconds);
    reset();
    // Doubling the tap age per sample requires twice the largest window in history.
    const auto capacity = 4 * halfLength(maximumMilliseconds) + 4;
    for (auto& line : lines)
        line.prepare(capacity);
}

void ReverseWindow::reset() noexcept
{
    for (auto& line : lines)
        line.reset();
    current = next = { targetLength, 0 };
    fade = 1.0f;
}

std::size_t ReverseWindow::halfLength(float milliseconds) const noexcept
{
    return static_cast<std::size_t>(std::lround(static_cast<double>(milliseconds) * rate / 2000.0));
}

void ReverseWindow::configure(float milliseconds, bool immediate) noexcept
{
    targetLength = halfLength(milliseconds);
    if (immediate && (current.halfLength != targetLength || fade < 1.0f))
    {
        current = next = { targetLength, 0 };
        fade = 1.0f;
    }
}

Stereo ReverseWindow::read(Window& window) const noexcept
{
    // As the write head moves forward, increasing the delay by two reads one sample backward.
    const auto newer = 2 * window.phase + 1;
    const auto older = newer + 2 * window.halfLength;
    const auto x = static_cast<float>(window.phase) / static_cast<float>(window.halfLength);
    const auto weight = x * x * (3.0f - 2.0f * x);
    Stereo result;
    for (std::size_t channel = 0; channel < result.size(); ++channel)
        result[channel] = std::lerp(lines[channel].readSample(older), lines[channel].readSample(newer), weight);
    if (++window.phase == window.halfLength)
        window.phase = 0;
    return result;
}

Stereo ReverseWindow::read() noexcept
{
    if (fade >= 1.0f && current.halfLength != targetLength)
    {
        next = { targetLength, 0 };
        fade = 0.0f;
    }

    auto output = read(current);
    if (fade < 1.0f)
    {
        const auto replacement = read(next);
        for (std::size_t channel = 0; channel < output.size(); ++channel)
            output[channel] = std::lerp(output[channel], replacement[channel], fade);
        fade += fadeStep;
        if (fade >= 1.0f)
            current = next;
    }
    return output;
}

void ReverseWindow::push(Stereo input) noexcept
{
    for (std::size_t channel = 0; channel < input.size(); ++channel)
        lines[channel].push(input[channel]);
}
} // namespace cyfrin
