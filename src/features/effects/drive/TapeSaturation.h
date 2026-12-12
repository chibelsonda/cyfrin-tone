#pragma once

#include "core/dsp/CausalOversampler.h"
#include "core/dsp/PeakingStage.h"

namespace cyfrin
{
class TapeSaturation
{
public:
    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        OnePole inputCoupling, recordEmphasis, playbackLoss, outputCoupling;
        float remanence = 0.0f;
    };

    std::array<Channel, 2> channels {};
    CausalOversampler oversampler;
    PeakingStage headBump;
    Smoother drive, wear, level;
    double sampleRate = 48000.0;
    float inputCoefficient = 0.0f, emphasisCoefficient = 0.0f, outputCoefficient = 0.0f;
};
} // namespace cyfrin
