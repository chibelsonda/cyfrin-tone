#include "features/effects/filters/LowPassFilter.h"

namespace cyfrin
{
void LowPassFilter::prepare(double rate) noexcept
{
    filter.prepare(rate, parameters[index(Param::lowPassCutoff)].initial,
                   parameters[index(Param::lowPassSlope)].initial > 0.5f);
}

void LowPassFilter::configure(const Values& values, bool immediate) noexcept
{
    filter.configure(param(values, Param::lowPassCutoff), param(values, Param::lowPassSlope) > 0.5f, immediate);
}
} // namespace cyfrin
