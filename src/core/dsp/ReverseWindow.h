#pragma once

#include "core/dsp/DelayLine.h"
#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
class ReverseWindow
{
public:
    void prepare(double sampleRate, float initialMilliseconds, float maximumMilliseconds);
    void reset() noexcept;
    void configure(float milliseconds, bool immediate) noexcept;
    Stereo read() noexcept;
    void push(Stereo input) noexcept;

private:
    struct Window
    {
        std::size_t halfLength = 1, phase = 0;
    };

    Stereo read(Window& window) const noexcept;
    std::size_t halfLength(float milliseconds) const noexcept;

    std::array<DelayLine, 2> lines;
    Window current, next;
    std::size_t targetLength = 1;
    double rate = 48000.0;
    float fade = 1, fadeStep = 0;
};
} // namespace cyfrin
