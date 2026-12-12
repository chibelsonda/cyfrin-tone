#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
class BluesOverdrive
{
public:
    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        OnePole coupling, body, envelope, dc, tone;
        float previousInput = 0.0f;
        float previousMagnitude = 1.0f;
    };

    std::array<Channel, 2> channels {};
    Smoother drive, body, tone, level;
    double sampleRate = 48000.0;
    float couplingCoefficient = 0.0f, bodyCoefficient = 0.0f, dcCoefficient = 0.0f;
    float attack = 0.0f, release = 0.0f;
};
} // namespace cyfrin
