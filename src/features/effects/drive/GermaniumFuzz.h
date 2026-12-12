#pragma once

#include "core/dsp/CausalOversampler.h"

namespace cyfrin
{
class GermaniumFuzz
{
public:
    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        OnePole inputCoupling, heating, tone, outputCoupling;
    };

    std::array<Channel, 2> channels {};
    CausalOversampler oversampler;
    Smoother fuzz, bias, tone, level;
    double sampleRate = 48000.0;
    float inputCoefficient = 0.0f, heatingCoefficient = 0.0f, outputCoefficient = 0.0f;
};
} // namespace cyfrin
