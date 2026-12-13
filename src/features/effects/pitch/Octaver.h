#pragma once

#include "core/dsp/MonophonicPitchTracker.h"

namespace cyfrin
{
class Octaver
{
public:
    void prepare(double sampleRate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    struct Channel
    {
        MonophonicPitchTracker tracker;
        Smoother increment, lock;
        double phase = 0;
    };

    std::array<Channel, 2> channels;
    Smoother dry, octave, sub, tone;
    double rate = 48000.0;
};
} // namespace cyfrin
