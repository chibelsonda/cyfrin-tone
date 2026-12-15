#pragma once

#include "core/dsp/DelayLine.h"
#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
/// Read overlapping reverse grains from stereo history while writes continue forward in time.
class ReverseWindow
{
public:
    /**
     * @brief Allocate history for the largest reverse window and initialize the timing transition.
     * @param sampleRate Processing rate in Hz.
     * @param initialMilliseconds Initial window length in ms.
     * @param maximumMilliseconds Largest supported window length in ms.
     * @pre Prepare outside the processing callback.
     */
    void prepare(double sampleRate, float initialMilliseconds, float maximumMilliseconds);
    /// Invalidate history and restart both read heads at the current target length.
    void reset() noexcept;
    /// Set a window length within the prepared range. Immediate changes restart the window. Other changes crossfade.
    void configure(float milliseconds, bool immediate) noexcept;
    /// Advance the reverse windows and return their weighted stereo frame.
    Stereo read() noexcept;
    /// Write one input frame after reading this frame's reverse output.
    void push(Stereo input) noexcept;

private:
    /// Current reverse grain length and read phase in samples.
    struct Window
    {
        std::size_t halfLength = 1, phase = 0;
    };

    /// Read and advance one pair of reverse grains using a smoothstep overlap.
    Stereo read(Window& window) const noexcept;
    /// Convert the full length in milliseconds to a rounded half-window in samples.
    std::size_t halfLength(float milliseconds) const noexcept;

    std::array<DelayLine, 2> lines;
    Window current, next;
    std::size_t targetLength = 1;
    double rate = 48000.0;
    float fade = 1, fadeStep = 0;
};
} // namespace cyfrin
