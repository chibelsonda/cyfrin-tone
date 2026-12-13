#pragma once

#include "core/dsp/MonophonicPitchTracker.h"

namespace cyfrin
{
inline constexpr std::array feedbackHarmonics { "Fundamental", "Octave", "Octave + fifth" };

class FeedbackSimulator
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
        double phase = 0.0;
        float pitch = 0.0f, reference = 0.0f, bloom = 0.0f;
        unsigned stableFrames = 0, quietFrames = 0;
    };

    std::array<Voice, 2> voices;
    Smoother level;
    double rate = 48000.0;
    float harmonic = 1.0f, riseStep = 0.0f, fallStep = 0.0f, referenceRetention = 0.0f;
    unsigned lockFrames = 0, muteFrames = 0;
};
} // namespace cyfrin
