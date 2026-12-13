#pragma once

#include "core/dsp/MonophonicPitchTracker.h"

namespace cyfrin
{
inline constexpr std::array guitarSynthWaveforms { "Sine", "Saw", "Pulse" };

class GuitarSynth
{
public:
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input, float enabled) noexcept;

private:
    struct Voice
    {
        MonophonicPitchTracker tracker;
        Smoother increment;
        std::array<OnePole, 2> lowpass;
        float phase = 0.0f, candidate = 0.0f, envelope = 0.0f;
        unsigned stableFrames = 0, quietFrames = 0;
    };

    std::array<Voice, 2> voices;
    Smoother sawWeight, pulseWeight, cutoff, mix;
    double rate = 48000.0;
    float attack = 0.0f, release = 0.0f, attackMs = 0.0f;
    unsigned lockFrames = 0, muteFrames = 0;
};
} // namespace cyfrin
