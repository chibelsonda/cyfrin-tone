#pragma once

#include "core/dsp/DelayLine.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
class RotarySpeaker
{
public:
    void prepare(double sampleRate);
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    struct Rotor
    {
        void prepare(double sampleRate, float excursionMilliseconds, float accelerationMilliseconds);
        Stereo process(Stereo band, float depth) noexcept;

        StereoLfo lfo;
        std::array<DelayLine, 2> lines;
        float center = 0, excursion = 0;
    };

    Rotor horn, drum;
    std::array<OnePole, 2> crossover;
    Smoother depth, mix;
    float crossoverCoefficient = 0;
};
} // namespace cyfrin
