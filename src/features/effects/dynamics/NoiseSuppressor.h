#pragma once

#include "core/dsp/ResonantStage.h"
#include "core/dsp/StereoPeakEnvelope.h"

namespace cyfrin
{
class NoiseSuppressor
{
public:
    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples) noexcept;
    float hissReduction() const noexcept { return attenuation.value; }

private:
    struct Notch
    {
        ResonantStage stage;
        double frequency = 0.0, damping = 1.0;
    };

    std::array<std::array<Notch, 3>, 2> humFilters {};
    std::array<Smoother, 2> humMix {};
    std::array<StateVariableFilter<float>, 2> hissFilters {};
    StereoPeakEnvelope detector;
    OnePole attenuation;
    Smoother hiss, floor, cutoff;
    double sampleRate = 48000.0;
    float openCoefficient = 0.0f, closeCoefficient = 0.0f;
};
} // namespace cyfrin
