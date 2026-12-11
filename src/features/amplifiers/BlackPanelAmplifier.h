#pragma once

#include "core/dsp/OversampledWaveshaper.h"
#include "core/dsp/StateVariableFilter.h"

namespace cyfrin
{
class BlackPanelAmplifier
{
public:
    void prepare(double rate) noexcept;
    void reset() noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    using MidBand = StateVariableFilter<float>;
    struct Channel
    {
        OnePole coupling, bright, bass, treble, supply, presence;
        MidBand middle;
    };

    OversampledWaveshaper oversampling;
    std::array<Channel, 2> channels {};
    Smoother gain, bright, bass, middle, treble, presence, sag, master;
    MidBand::Coefficients midBand {};
    float couplingCoefficient = 0, brightCoefficient = 0, bassCoefficient = 0, trebleCoefficient = 0;
    float supplyCoefficient = 0, presenceCoefficient = 0;
};
} // namespace cyfrin
