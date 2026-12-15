#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
/**
 * @brief Stereo-linked peak limiter with an immediate gain reduction path.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class Limiter
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate) noexcept;
    /**
     * @brief Update ceiling, input drive, and release.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /// Configure input drive in dB, sample-peak ceiling in dBFS, and release time in milliseconds.
    /// Use the processing owner after prepare(). Immediate controls take effect on the next sample.
    void configure(float driveDb, float ceilingDb, float releaseMs, bool immediate) noexcept;
    /// Restore unity gain so the next frame starts without residual gain reduction.
    void reset() noexcept { gain = 1.0f; }
    /**
     * @brief Apply the common gain required by the current peak and release towards unity.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;
    float gainReduction() const noexcept;

private:
    Smoother drive, ceiling, release;
    double rate = 48000.0;
    float gain = 1.0f;
};
} // namespace cyfrin
