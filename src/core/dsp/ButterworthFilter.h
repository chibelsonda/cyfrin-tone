#pragma once

#include "core/dsp/DspPrimitives.h"
#include "core/dsp/StateVariableFilter.h"

namespace cyfrin
{
enum class PassBand { low, high };

struct ButterworthResponse
{
    static constexpr int slopeDbPerOctave(bool steep) noexcept { return steep ? 24 : 12; }
    static ButterworthResponse design(double rate, float cutoff, bool steep, PassBand pass) noexcept;
    double magnitudeDb(double warpedFrequency) const noexcept;

    double warpedCutoff;
    bool steep;
    PassBand pass;
};

template<PassBand Pass>
class ButterworthFilter
{
public:
    void prepare(double rate, float initialCutoff, bool initialSteep) noexcept;
    void configure(float frequency, bool steep, bool immediate) noexcept;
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
