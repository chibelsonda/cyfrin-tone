#pragma once

#include "features/effects/delay/CrossfadingStereoDelay.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
class TapeEcho
{
public:
    void prepare(double sampleRate);
    void reset() noexcept;
    void configure(const Values& values, double bpm, bool immediate) noexcept;
    Stereo process(Stereo input, float sendGain = 1.0f) noexcept;

private:
    CrossfadingStereoDelay tape;
    std::array<OnePole, 2> playbackLow, outputLow;
    StereoLfo wowMotion, flutterMotion;
    Smoother feedback, wow, flutter, headroom, mix;
    float samplesPerMillisecond = 48.0f;
    float playbackCoefficient = 0, bassCoefficient = 0;
};
} // namespace cyfrin
