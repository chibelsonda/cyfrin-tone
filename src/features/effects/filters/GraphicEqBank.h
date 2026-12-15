#pragma once

#include "core/dsp/PeakingStage.h"

namespace cyfrin
{
/// Maps one gain parameter to the fixed center frequency in Hz.
struct GraphicEqBand
{
    Param parameter;
    float frequency;
};

template<std::size_t Count>
/// Shared cascade for fixed-center graphic equalizer bands.
class GraphicEqBank
{
public:
    /// Prepare each band at the processing sample rate in Hz.
    void prepare(double rate) noexcept
    {
        for (std::size_t i = 0; i < filters.size(); ++i)
            filters[i].prepare(rate, bands[i].frequency, quality);
    }

    /// Read the band gains in dB and optionally snap them to their new values.
    void configure(const Values& values, bool immediate) noexcept
    {
        for (std::size_t i = 0; i < filters.size(); ++i)
            filters[i].configure(param(values, bands[i].parameter), immediate);
    }

    /// Apply the cascade to one stereo input frame.
    Stereo process(Stereo input) noexcept
    {
        for (auto& filter : filters)
            input = filter.process(input);
        return input;
    }

protected:
    GraphicEqBank(const std::array<GraphicEqBand, Count>& layout, float q) noexcept : bands(layout), quality(q) {}

private:
    const std::array<GraphicEqBand, Count>& bands;
    std::array<PeakingStage, Count> filters;
    const float quality;
};
} // namespace cyfrin
