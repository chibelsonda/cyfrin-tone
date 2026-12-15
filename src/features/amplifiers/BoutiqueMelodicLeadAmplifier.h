#pragma once

#include "core/dsp/OversampledWaveshaper.h"

namespace cyfrin
{
/**
 * @brief Lead amplifier with sustain and silk voicing controls.
 *
 * One processing owner advances the per-channel state after preparation.
 */
class BoutiqueMelodicLeadAmplifier
{
public:
    /**
     * @brief Prepare the 4× nonlinear stage and rate-dependent filters.
     * @param rate Base sample rate in Hz.
     * @pre Exclude processing during preparation.
     */
    void prepare(double rate) noexcept;
    /// Clear the circuit and oversampling histories before the inactive model returns to the mix.
    void reset() noexcept;
    /**
     * @brief Update sustain, silk, gain, EQ, sag, and master controls.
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
        OnePole coupling, envelope, interstage, silk, bass, treble, supply, presence;
    };

    OversampledWaveshaper oversampling;
    std::array<Channel, 2> channels {};
    Smoother gain, bass, middle, treble, presence, sag, master, sustain, silk;
    float couplingCorner = 0, interstageCorner = 0, silkCorner = 0;
    float bassCorner = 0, trebleCorner = 0, supplyCorner = 0, presenceCorner = 0;
    float envelopeAttack = 0, envelopeRelease = 0;
};
} // namespace cyfrin
