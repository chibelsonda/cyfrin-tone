#pragma once

#include "core/dsp/OversampledWaveshaper.h"

namespace cyfrin
{
/**
 * @brief Vintage clean amplifier with adjustable clipping headroom.
 *
 * One processing owner advances the per-channel state after preparation.
 */
class VintageCleanAmplifier
{
public:
    /**
     * @brief Prepare the 4× nonlinear stage and rate-dependent filters.
     * @param rate Base sample rate in Hz.
     * @pre Exclude processing during preparation.
     */
    void prepare(double rate) noexcept;
    /// Clear the circuit and oversampling histories before the inactive model returns to the mix.
    void reset() noexcept
    {
        channels = {};
        oversampling.reset();
    }
    /**
     * @brief Update headroom, gain, EQ, presence, sag, and master controls.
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
    struct Channel { OnePole coupling, bass, treble, supply, presence; };
    OversampledWaveshaper oversampling;
    std::array<Channel, 2> channels {};
    Smoother gain, bass, middle, treble, presence, sag, master, headroom;
    float couplingCoefficient = 0, bassCoefficient = 0, trebleCoefficient = 0;
    float supplyCoefficient = 0, presenceCoefficient = 0;
};
} // namespace cyfrin
