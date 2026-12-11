#pragma once

#include "core/dsp/DelayLine.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
class DiffusedReverbTank
{
public:
    using DiffusionTimes = std::array<float, 4>;
    using DelayTimes = std::array<float, 8>;

    void prepare(double sampleRate, DiffusionTimes diffusionTimes, DelayTimes delayTimes,
                 float maximumModulationMilliseconds = 0.35f);
    void reset() noexcept;
    void configure(float scale, float rt60, float diffusionPercent, float modulationPercent, float dampingHz,
                   bool immediate) noexcept;
    Stereo process(Stereo input, float scale) noexcept;

private:
    std::array<DelayLine, 4> diffusers;
    std::array<DelayLine, 8> lines;
    DiffusionTimes diffuserTimes {};
    DelayTimes tankTimes {};
    std::array<OnePole, 8> damping, dc;
    std::array<Smoother, 8> decay;
    StereoLfo slowMotion, fastMotion;
    Smoother diffusion, modulation, dampingCoefficient;
    float dcCoefficient = 0.0f, samplesPerMillisecond = 48.0f, maximumModulation = 0.35f;
    double rate = 48000.0;
};
} // namespace cyfrin
