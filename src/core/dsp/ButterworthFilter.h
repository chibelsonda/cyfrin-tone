#pragma once

#include "core/dsp/DspPrimitives.h"
#include "core/dsp/StateVariableFilter.h"

namespace cyfrin
{
/// Select whether the filter passes low or high frequencies.
enum class PassBand { low, high };

/// Coefficient model shared between the Butterworth processor and response plotting.
struct ButterworthResponse
{
    static constexpr int slopeDbPerOctave(bool steep) noexcept { return steep ? 24 : 12; }
    /// Design a 12 or 24 dB/octave response at the given sample rate and cutoff in Hz.
    static ButterworthResponse design(double rate, float cutoff, bool steep, PassBand pass) noexcept;
    /// Return amplitude in dB at a prewarped digital frequency.
    double magnitudeDb(double warpedFrequency) const noexcept;

    double warpedCutoff;
    bool steep;
    PassBand pass;
};

template<PassBand Pass>
/// Stereo Butterworth cascade with variable cutoff and a smoothed slope transition.
class ButterworthFilter
{
public:
    /// Initialize the filter at the sample rate and cutoff in Hz with the chosen slope.
    void prepare(double rate, float initialCutoff, bool initialSteep) noexcept;
    /// Set the cutoff in Hz and steep slope flag. Immediate changes bypass the parameter transition.
    void configure(float frequency, bool steep, bool immediate) noexcept;
    /// Filter one stereo frame with the current interpolated response.
    Stereo process(Stereo input) noexcept;

private:
    using Cell = StateVariableFilter<double>;
    struct Section
    {
        double process(std::size_t channel, double input, Cell::Coefficients coefficients) noexcept;
        std::array<Cell, 2> cells;
    };

    Section gentle, steepFirst, steepSecond;
    Smoother cutoff, slope;
    double rate = 48000.0;
    float previousCutoff = 0.0f;
};

extern template class ButterworthFilter<PassBand::low>;
extern template class ButterworthFilter<PassBand::high>;
} // namespace cyfrin
