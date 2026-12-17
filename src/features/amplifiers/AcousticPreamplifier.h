#pragma once

#include "core/dsp/OversampledWaveshaper.h"
#include "core/dsp/StateVariableFilter.h"

namespace cyfrin
{
/**
 * @brief Acoustic DI preamp with body shaping and a frequency-selective notch.
 *
 * One processing owner advances the per-channel state after preparation.
 */
class AcousticPreamplifier
{
public:
    /**
     * @brief Prepare the nonlinear stage and rate-dependent filters.
     * @param rate Base sample rate in Hz.
     * @param mode Ratio for the prepared nonlinear stage.
     * @pre Exclude processing during preparation.
     */
    void prepare(double rate, OversamplingMode mode = OversamplingMode::standard) noexcept;
    /// Clear the circuit and oversampling histories before the inactive model returns to the mix.
    void reset() noexcept;
    /**
     * @brief Update body, notch, and output controls with a fixed 2 dB output trim after the preamp.
     * @param values Complete parameter bank in engineering units.
     * @param immediate True to snap controls to their targets.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Run both channels through the oversampled amplifier and decimate the result.
     * @param input One input frame in linear amplitude.
     * @return One amplifier output frame at the base rate.
     */
    Stereo process(Stereo input) noexcept;

private:
    /// Independent filter and circuit history for one channel.
    struct Channel
    {
        OnePole coupling, bandwidth, bass, treble, presence, supply;
        StateVariableFilter<float> middle, notch;
    };

    SelectableWaveshaper oversampling;
    std::array<Channel, 2> channels {};
    Smoother gain, bass, middle, treble, presence, sag, master, notchFrequency, notch;
    StateVariableFilter<float>::Coefficients midBand {};
    double oversampledRate = 192000.0;
    float couplingCorner = 0, bandwidthCorner = 0, bassCorner = 0, trebleCorner = 0;
    float presenceCorner = 0, supplyCorner = 0;
};
} // namespace cyfrin
