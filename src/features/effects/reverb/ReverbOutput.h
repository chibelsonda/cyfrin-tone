#pragma once

#include "core/dsp/TailMix.h"

namespace cyfrin
{
/// Shared stereo width, filtering, and tail-preserving blend for reverb returns.
class ReverbOutput
{
public:
    /// Initialize return filtering and smoothing for a sample rate in Hz.
    void prepare(double sampleRate) noexcept
    {
        rate = sampleRate;
        for (auto* control : { &lowCut, &highCut, &width, &mix })
            setSpeed(*control, 30.0f, rate);
        reset();
    }

    void reset() noexcept { lowState = highState = {}; }

    /// Update high and low cutoffs in Hz, stereo width and mix in percent, and optionally snap the controls.
    void configure(float lowHz, float highHz, float widthPercent, float mixPercent, bool immediate) noexcept
    {
        update(lowCut, lowpassCoefficient(lowHz, rate), immediate);
        update(highCut, lowpassCoefficient(highHz, rate), immediate);
        update(width, widthPercent * 0.01f, immediate);
        update(mix, mixPercent * 0.01f, immediate);
    }

    /// Filter and pan the wet return, then blend it with dry audio without abruptly cutting an existing tail.
    Stereo process(Stereo dry, Stereo wet, float sendGain) noexcept
    {
        const auto low = lowCut.next();
        const auto high = highCut.next();
        for (std::size_t channel = 0; channel < wet.size(); ++channel)
            wet[channel] = highState[channel].process(wet[channel] - lowState[channel].process(wet[channel], low), high);
        const auto mid = 0.5f * (wet[0] + wet[1]);
        const auto spread = width.next();
        return mixWithTail(dry, { std::lerp(mid, wet[0], spread), std::lerp(mid, wet[1], spread) }, mix.next(), sendGain);
    }

private:
    std::array<OnePole, 2> lowState, highState;
    Smoother lowCut, highCut, width, mix;
    double rate = 48000.0;
};
} // namespace cyfrin
