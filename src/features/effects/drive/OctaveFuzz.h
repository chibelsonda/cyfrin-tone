#pragma once

#include "core/dsp/CausalOversampler.h"

namespace cyfrin
{
class OctaveFuzz
{
public:
    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        OnePole inputCoupling, rectifierInput, rectifierCoupling, tone, outputCoupling;
    };

    std::array<Channel, 2> channels {};
    CausalOversampler oversampler;
    Smoother fuzz, octave, tone, level;
    double sampleRate = 48000.0;
    float inputCoefficient = 0.0f, rectifierCoefficient = 0.0f;
    float rectifierDcCoefficient = 0.0f, outputCoefficient = 0.0f;
};
} // namespace cyfrin
