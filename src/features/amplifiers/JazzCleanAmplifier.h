#pragma once

#include "core/dsp/OversampledWaveshaper.h"
#include "core/dsp/StateVariableFilter.h"

namespace cyfrin
{
/**
 * @brief Clean jazz circuit with input pad and warmth controls.
 *
 * One processing owner advances the per-channel state after preparation.
 */
class JazzCleanAmplifier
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
     * @brief Update pad, warmth, gain, EQ, presence, sag, and master controls.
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
        OnePole coupling, bandwidth, bass, treble, warmth, supply, presence;
        StateVariableFilter<float> middle;
    };

    SelectableWaveshaper oversampling;
    std::array<Channel, 2> channels {};
    Smoother gain, pad, bass, middle, treble, warmth, sag, presence, master;
    StateVariableFilter<float>::Coefficients midBand {};
    float couplingCorner = 0, bandwidthCorner = 0, bassCorner = 0, trebleCorner = 0;
    float warmthCorner = 0, supplyCorner = 0, presenceCorner = 0;
};
} // namespace cyfrin
