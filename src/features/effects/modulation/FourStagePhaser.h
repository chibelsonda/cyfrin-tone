#pragma once

#include "core/dsp/DspPrimitives.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
/**
 * @brief Four-stage all-pass phaser with a recirculating signal path.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class FourStagePhaser
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate) noexcept;
    /**
     * @brief Update rate in Hz, sweep depth, width, regeneration, and wet mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Sweep the all-pass coefficients and combine the phase-shifted return with dry audio.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;

private:
    struct Channel
    {
        std::array<AllPassLattice, 4> stages;
        float previousWet = 0;
    };

    std::array<Channel, 2> channels;
    StereoLfo lfo;
    Smoother depth, feedback, mix;
    double prewarpScale = 0;
};
} // namespace cyfrin
