#pragma once

#include "core/dsp/DelayLine.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
class ThroughZeroFlanger
{
public:
    static constexpr std::size_t referenceDelay(double sampleRate) noexcept
    {
        return static_cast<std::size_t>(sampleRate * 0.002 + 0.5);
    }

    void prepare(double sampleRate);
    void reset() noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input, float enabled = 1.0f) noexcept;

private:
    std::array<DelayLine, 2> lines;
    StereoLfo lfo;
    Smoother depth, mix;
    std::size_t referenceSamples = 96;
    float maximumSweep = 76.8f;
};
} // namespace cyfrin
