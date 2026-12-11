#pragma once

#include "core/dsp/DspPrimitives.h"
#include "core/dsp/StateVariableFilter.h"

#include <complex>

namespace cyfrin
{
class PeakingStage
{
public:
    struct Response
    {
        double warpedCentre;
        double numeratorDamping;
        double denominatorDamping;

        std::complex<double> transfer(double warpedFrequency) const noexcept;
        double magnitudeDb(double warpedFrequency) const noexcept;
    };

    static constexpr double upperFrequencyLimit(double rate) noexcept { return rate * 0.49; }
    static constexpr bool supports(double rate, float frequency) noexcept { return frequency < upperFrequencyLimit(rate); }
    static Response response(double rate, float frequency, float q, float gain) noexcept;

    void prepare(double rate, float frequency, float quality) noexcept;
    void configure(float gain, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    Smoother amplitude;
    std::array<StateVariableFilter<float>, 2> cells;
    float frequencyFactor = 0.0f, q = 1.0f, targetGain = 0.0f;
};
} // namespace cyfrin
