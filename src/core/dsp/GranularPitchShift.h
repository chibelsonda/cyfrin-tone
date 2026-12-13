#pragma once

#include "core/dsp/ButterworthFilter.h"
#include "core/dsp/DelayLine.h"

namespace cyfrin
{
class GranularPitchShift
{
public:
    void prepare(double sampleRate, double maximumAgeStep, float cutoff);
    void configure(double ratio, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    struct Grain
    {
        double age = 0.0;
        double step = 0.0;
    };

    Grain newGrain() const noexcept;
    double alignmentOffset(double nominal, double reference) const noexcept;
    Stereo read(Grain grain, Stereo input) const noexcept;

    std::array<DelayLine, 2> lines;
    ButterworthFilter<PassBand::low> bandLimit;
    Grain previous, current;
    double step = 0.0, centre = 0.0;
    std::size_t hop = 1, frame = 0;
    int searchRadius = 1, searchStride = 1, probeStride = 1;
};
} // namespace cyfrin
