#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
/**
 * @brief Stereo-linked optical-style compressor with program-dependent recovery.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class OpticalCompressor
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param rate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double rate) noexcept;
    /**
     * @brief Update threshold, attack, makeup, and parallel mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Update the optical-style gain envelope and blend compressed and dry audio.
     * @param samples One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo samples) noexcept;
    float gainReduction() const noexcept { return reductionDb; }

private:
    OnePole detector, fastCell, slowCell;
    Smoother threshold, attack, mix, makeup;
    double sampleRate = 48000.0;
    float detectorAttack = 0.0f, detectorRelease = 0.0f;
    float fastRelease = 0.0f, slowAttack = 0.0f, slowRelease = 0.0f;
    float reductionDb = 0.0f;
};
} // namespace cyfrin
