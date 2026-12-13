#pragma once

#include "features/effects/pitch/SpectralPitchShift.h"

namespace cyfrin
{
class PolyphonicPitch
{
public:
    static constexpr std::size_t latencyFor(double rate) noexcept { return SpectralPitchShift::latencyFor(rate); }
    void prepare(double sampleRate);
    void reset() noexcept { shifter.reset(); }
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input, float enabled) noexcept;

private:
    SpectralPitchShift shifter;
    Smoother ratio, mix;
};
} // namespace cyfrin
