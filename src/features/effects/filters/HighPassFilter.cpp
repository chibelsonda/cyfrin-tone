#include "features/effects/filters/HighPassFilter.h"

namespace cyfrin
{
void HighPassFilter::prepare(double rate) noexcept
{
    filter.prepare(rate, parameters[index(Param::highPassCutoff)].initial,
                   parameters[index(Param::highPassSlope)].initial > 0.5f);
}

void HighPassFilter::configure(const Values& values, bool immediate) noexcept
{
    filter.configure(param(values, Param::highPassCutoff), param(values, Param::highPassSlope) > 0.5f, immediate);
}
} // namespace cyfrin
