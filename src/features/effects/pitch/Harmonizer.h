#pragma once

#include "core/dsp/GranularPitchShift.h"
#include "core/dsp/MonophonicPitchTracker.h"

namespace cyfrin
{
class Harmonizer
{
public:
    void prepare(double sampleRate);
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    void updateNote(float hertz) noexcept;
    void updateHarmony(bool immediate) noexcept;

    std::array<MonophonicPitchTracker, 2> trackers;
    GranularPitchShift voice;
    Smoother mix, lock;
    float previousPitch = 0.0f;
    int note = -1, key = 0, shift = 0;
    std::size_t scale = 0, interval = 0, trackingChannel = 0;
};
} // namespace cyfrin
