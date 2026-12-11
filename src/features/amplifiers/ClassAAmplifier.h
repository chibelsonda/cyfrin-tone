#pragma once

#include "core/dsp/OversampledWaveshaper.h"

namespace cyfrin
{
class ClassAAmplifier
{
public:
    void prepare(double rate) noexcept;
    void reset() noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    struct Channel
    {
        OnePole coupling, chimeBand, bass, treble, supply, presence;
        float cutReflectedWave = 0.0f;
    };

    OversampledWaveshaper oversampling;
    std::array<Channel, 2> channels {};
    Smoother gain, bass, middle, treble, presence, sag, master, cut, chime;
    float couplingCorner = 0, chimeCorner = 0, bassCorner = 0, trebleCorner = 0;
    float supplyCorner = 0, presenceCorner = 0, cutAdaptation = 0;
};
} // namespace cyfrin
