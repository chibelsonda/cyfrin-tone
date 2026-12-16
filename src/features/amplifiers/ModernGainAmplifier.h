#pragma once

#include "core/dsp/OversampledWaveshaper.h"

namespace cyfrin
{
/**
 * @brief High-gain circuit with input tightening and a resonance control.
 *
 * One processing owner advances the per-channel state after preparation.
 */
class ModernGainAmplifier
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
     * @brief Update tightness, resonance, gain, EQ, sag, and master controls.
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
        OnePole inputCoupling, tightShelf, interstageCoupling, interstageTone;
        OnePole bass, treble, supply, presence, resonanceUpper, resonanceLower;
    };
    SelectableWaveshaper oversampling;
    std::array<Channel, 2> channels {};
    Smoother firstGain, secondGain, bass, middle, treble, presence, sag, master, resonance, tight;
    float inputCoupling = 0, tightShelf = 0, interstageCoupling = 0, interstageTone = 0;
    float bassCorner = 0, trebleCorner = 0, supplyCorner = 0, presenceCorner = 0;
    float resonanceUpper = 0, resonanceLower = 0;
};
} // namespace cyfrin
