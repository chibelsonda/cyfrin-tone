#pragma once

#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
/**
 * @brief All-pass phaser with selectable stage count.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class MultiStagePhaser
{
public:
    static constexpr std::array<std::size_t, 3> stageCounts { 6, 8, 12 };

    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate) noexcept;
    /**
     * @brief Update rate in Hz, sweep depth, width, regeneration, stage count, and wet mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Sweep the active all-pass stages and mix their phase-shifted return.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;

private:
    struct Channel
    {
        std::array<AllPassLattice, stageCounts.back()> stages;
        float previousWet = 0.0f;
    };

    std::array<Channel, 2> channels;
    StereoLfo lfo;
    Smoother depth, feedback, mix;
    std::array<Smoother, stageCounts.size()> tapWeights;
    double prewarpScale = 0.0;
};
} // namespace cyfrin
