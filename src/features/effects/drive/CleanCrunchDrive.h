#pragma once

#include "core/dsp/CausalOversampler.h"

namespace cyfrin
{
class CleanCrunchDrive
{
public:
    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        OnePole inputCoupling, feedbackBass, outputCoupling, toneLow;
    };

    std::array<Channel, 2> channels {};
    CausalOversampler oversampler;
    Smoother drive, headroom, tone, level;
    float inputCoefficient = 0.0f, feedbackCoefficient = 0.0f;
    float outputCoefficient = 0.0f, toneCoefficient = 0.0f;
};
} // namespace cyfrin
