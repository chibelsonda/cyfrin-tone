#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
/**
 * @brief Parallel branch mixer with per-branch level and pan.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class BranchMixer
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate) noexcept;
    /**
     * @brief Update branch gain and pan.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Apply the branch controls and combine aligned branch audio.
     * @param branchA Aligned first branch frame.
     * @param branchB Aligned second branch frame.
     * @param blendAmount Normalized weight of branch B in [0, 1].
     * @param stereoOutput Whether to apply stereo pan.
     * @return The combined branch output.
     */
    Stereo process(Stereo branchA, Stereo branchB, float blendAmount, bool stereoOutput) noexcept;
    /// Snapshot each branch's linear channel gains, including its current mute ramp and blend weight.
    std::array<Stereo, 2> currentGains(float blendAmount, bool stereoOutput) const noexcept;

private:
    /// Smoothed linear gain and pan for one branch.
    struct Strip
    {
        /// Advance the strip controls and apply them to one sample frame.
        Stereo process(Stereo input, bool stereoOutput) noexcept;
        /// Apply the current controls without advancing their ramps.
        Stereo apply(Stereo input, bool stereoOutput) const noexcept;
        Smoother gain, pan;
    };

    std::array<Strip, branchMixerControls.size()> strips;
};
} // namespace cyfrin
