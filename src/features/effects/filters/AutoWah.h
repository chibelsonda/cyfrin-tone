#pragma once

#include "core/dsp/StereoPeakEnvelope.h"
#include "core/dsp/WahResonator.h"

namespace cyfrin
{
/**
 * @brief Envelope-controlled wah with adjustable sweep and timing.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class AutoWah
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param rate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double rate) noexcept;
    /**
     * @brief Update detector sensitivity, sweep range, attack, and release.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Drive the wah filter with the smoothed input envelope.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;
    float position() const noexcept { return sweep.current * 100.0f; }

private:
    WahResonator resonator;
    std::array<double, 65> warpedCentres {};
    Smoother sensitivity, range, sweep;
    StereoPeakEnvelope envelope;
};
} // namespace cyfrin
