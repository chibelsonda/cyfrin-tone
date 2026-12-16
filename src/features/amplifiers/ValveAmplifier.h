#pragma once

#include "core/dsp/OversampledWaveshaper.h"

namespace cyfrin
{
/**
 * @brief Valve amplifier circuit with supply sag and depth voicing.
 *
 * One processing owner advances the per-channel state after preparation.
 */
class ValveAmplifier
{
public:
    /**
     * @brief Prepare the nonlinear stage and rate-dependent filters.
     * @param sampleRate Base sample rate in Hz.
     * @param mode Ratio for the prepared nonlinear stage.
     * @pre Exclude processing during preparation.
     */
    void prepare(double sampleRate, OversamplingMode mode = OversamplingMode::standard) noexcept;
    /// Clear the circuit and oversampling histories before the inactive model returns to the mix.
    void reset() noexcept
    {
        channels = {};
        waveshaper.reset();
    }
    /**
     * @brief Update depth, gain, EQ, presence, sag, and master controls.
     * @param values Complete parameter bank in engineering units.
     * @param immediate True to snap controls to their targets.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Run both channels through the oversampled amplifier and decimate the result.
     * @param samples One input frame in linear amplitude.
     * @return One amplifier output frame at the base rate.
     */
    Stereo process(Stereo samples) noexcept;

private:
    /// Independent filter and circuit history for one channel.
    struct Channel
    {
        OnePole low, high, tone, sag, depth;
    };
    SelectableWaveshaper waveshaper;
    std::array<Channel, 2> channels {};
    Smoother gain, bass, middle, treble, presence, sag, level, depth;
    float lowCoefficient = 0, highCoefficient = 0, sagCoefficient = 0, guitarCut = 0, depthCoefficient = 0;
};
} // namespace cyfrin
