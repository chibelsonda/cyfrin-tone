#pragma once

#include "core/dsp/OversampledWaveshaper.h"
#include "core/dsp/StateVariableFilter.h"

namespace cyfrin
{
/**
 * @brief Clean-oriented circuit with switchable bright voicing.
 *
 * One processing owner advances the per-channel state after preparation.
 */
class BlackPanelAmplifier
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
     * @brief Update bright, gain, EQ, sag, presence, and master controls.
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
    using MidBand = StateVariableFilter<float>;
    /// Independent filter and circuit history for one channel.
    struct Channel
    {
        OnePole coupling, bright, bass, treble, supply, presence;
        MidBand middle;
    };

    SelectableWaveshaper oversampling;
    std::array<Channel, 2> channels {};
    Smoother gain, bright, bass, middle, treble, presence, sag, master;
    MidBand::Coefficients midBand {};
    float couplingCoefficient = 0, brightCoefficient = 0, bassCoefficient = 0, trebleCoefficient = 0;
    float supplyCoefficient = 0, presenceCoefficient = 0;
};
} // namespace cyfrin
