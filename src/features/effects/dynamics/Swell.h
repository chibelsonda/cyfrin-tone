#pragma once

#include "core/dsp/StereoPeakEnvelope.h"

namespace cyfrin
{
class Swell
{
public:
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input, float enabled) noexcept;

private:
    StereoPeakEnvelope fast, baseline;
    Smoother mix;
    double rate = 48000.0, phase = 0.0, attackStep = 0.0;
    float threshold = 0.0f, gain = 0.0f, fallStep = 0.0f;
    unsigned minimumRetriggerFrames = 0, framesUntilRetrigger = 0;
    unsigned rearmFrames = 0, quietFrames = 0;
    bool active = false, previousTransient = false;
};
} // namespace cyfrin
