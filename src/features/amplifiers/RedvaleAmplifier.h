#pragma once

#include "core/dsp/OversampledWaveshaper.h"
#include "core/dsp/StateVariableFilter.h"

namespace cyfrin
{
/**
 * @brief Two-channel American amplifier with cascaded clipping and post-drive voicing.
 *
 * Each prepared oversampling ratio has separate stereo filter and supply histories.
 * One processing owner advances the histories. Preparation excludes processing.
 */
class RedvaleAmplifier
{
public:
    /// Prepare rate-dependent filters and the decimator at the base rate in Hz.
    void prepare(double rate, OversamplingMode mode = OversamplingMode::standard) noexcept;
    /// Clear circuit and decimator history before an inactive voice returns to the mix.
    void reset() noexcept;
    /// Set the channel gain, drive and master targets from the rig's engineering units.
    void configure(const Values& values, bool immediate) noexcept;
    /// Process one stereo frame in linear amplitude, blending channel voicings during a switch.
    Stereo process(Stereo input) noexcept;

private:
    /// Holds the circuit history for one audio channel.
    struct Channel
    {
        OnePole inputCoupling, bright, interstageCoupling, interstageTone, bass, treble, supply, presence;
        OnePole normalShelf, normalTop;
        StateVariableFilter<float> lowResonance, normalMidDip, overdriveMidDip;
    };
    SelectableWaveshaper oversampling;
    std::array<Channel, 2> channels {};
    Smoother firstGain, secondGain, inputShelf, bass, middle, treble, presence, depth, sag, master;
    Smoother overdriveVoicing;
    float inputCorner = 0, brightCorner = 0, couplingCorner = 0, interstageCorner = 0;
    float bassCorner = 0, trebleCorner = 0, supplyCorner = 0, presenceCorner = 0;
    float normalShelfCorner = 0, normalTopCorner = 0;
    StateVariableFilter<float>::Coefficients lowResonance {}, normalMidDip {}, overdriveMidDip {};
};
} // namespace cyfrin
