#pragma once

#include "core/dsp/PeakingStage.h"

namespace cyfrin
{
struct GraphicEqBand
{
    Param parameter;
    float frequency;
};

template<std::size_t Count>
class GraphicEqBank
{
public:
    void prepare(double rate) noexcept
    {
        for (std::size_t i = 0; i < filters.size(); ++i)
            filters[i].prepare(rate, bands[i].frequency, quality);
    }

    void configure(const Values& values, bool immediate) noexcept
    {
        for (std::size_t i = 0; i < filters.size(); ++i)
            filters[i].configure(param(values, bands[i].parameter), immediate);
    }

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
