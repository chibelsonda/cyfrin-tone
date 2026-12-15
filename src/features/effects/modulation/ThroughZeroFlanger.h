#pragma once

#include "core/dsp/DelayLine.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
/**
 * @brief Flanger with a delayed reference that the modulated tap can cross.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class ThroughZeroFlanger
{
public:
    static constexpr std::size_t referenceDelay(double sampleRate) noexcept
    {
        return static_cast<std::size_t>(sampleRate * 0.002 + 0.5);
    }

    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate);
    /// Discard accumulated processing history while retaining prepared storage.
    void reset() noexcept;
    /**
     * @brief Update rate in Hz, depth, stereo width, and wet mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Blend the moving tap with a delayed reference that preserves latency when bypassed.
     * @param input One stereo frame in linear amplitude.
     * @param enabled Normalized effect engagement in [0, 1].
     * @return The stereo blend at the fixed reference delay.
     */
    Stereo process(Stereo input, float enabled = 1.0f) noexcept;

private:
    std::array<DelayLine, 2> lines;
    StereoLfo lfo;
    Smoother depth, mix;
    std::size_t referenceSamples = 96;
    float maximumSweep = 76.8f;
};
} // namespace cyfrin
