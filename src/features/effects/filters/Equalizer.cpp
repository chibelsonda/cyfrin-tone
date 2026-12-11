#include "features/effects/filters/Equalizer.h"

namespace cyfrin
{
void Equalizer::prepare(double sampleRate) noexcept
{
    rate = sampleRate;
    filter.prepare(rate);
}
void Equalizer::configure(const Values& values, bool immediate) noexcept
{
    filter.configure(PeakingFilter::design(rate, param(values, Param::eqFrequency),
                                          param(values, Param::eqQ), param(values, Param::eqGain)), immediate);
}
Stereo Equalizer::process(Stereo samples) noexcept
{
    return filter.process(samples);
}
} // namespace cyfrin
