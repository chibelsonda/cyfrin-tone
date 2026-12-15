#pragma once

#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
/**
 * @brief Phase modulation driven by a shaped approximation of a lamp cycle.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class OpticalVibe
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate) noexcept;
    /**
     * @brief Update rate in Hz, depth, stereo width, and vibe mode.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Modulate the phase response and apply the dry blend for the selected mode.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;

private:
    struct Channel
    {
        OnePole lamp;
        std::array<AllPassLattice, 4> stages;
    };

    std::array<Channel, 2> channels;
    std::array<double, 4> centerPoles {};
    StereoLfo lfo;
    Smoother depth, mix;
    float lampRise = 0, lampFall = 0;
};
} // namespace cyfrin
