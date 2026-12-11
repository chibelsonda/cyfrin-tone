#pragma once

#include "core/dsp/ReverseWindow.h"

namespace cyfrin
{
class ReverseDelay
{
public:
    void prepare(double sampleRate);
    void reset() noexcept;
    void configure(const Values& values, double bpm, bool immediate) noexcept;
    Stereo process(Stereo input, float sendGain = 1.0f) noexcept;

private:
    ReverseWindow reverse;
    std::array<OnePole, 2> feedbackLow;
    Smoother feedback, tone, mix;
    double rate = 48000.0;
};
} // namespace cyfrin
