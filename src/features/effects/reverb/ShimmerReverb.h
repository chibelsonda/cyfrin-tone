#pragma once

#include "core/dsp/OctaveUp.h"
#include "features/effects/delay/CrossfadingStereoDelay.h"
#include "features/effects/reverb/DiffusedReverbTank.h"
#include "features/effects/reverb/ReverbOutput.h"

namespace cyfrin
{
/**
 * @brief Diffuse reverb that reinjects a pitch-shifted part of its tail.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class ShimmerReverb
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate);
    /// Discard accumulated processing history while retaining prepared storage.
    void reset() noexcept;
    /**
     * @brief Update shimmer amount, predelay, size, RT60, diffusion, damping, modulation, and return voicing.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Feed the pitch-shifted tail back into the tank to build the shimmer.
     * @param input One stereo frame in linear amplitude.
     * @param sendGain Normalized input send in [0, 1]. Zero lets the existing tail decay.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input, float sendGain = 1.0f) noexcept;

private:
    CrossfadingStereoDelay preDelay;
    OctaveUp pitch;
    std::array<DelayLine, 2> octaveReturns;
    Stereo octaveReturnTaps {};
    DiffusedReverbTank tank;
    Smoother size, shimmer;
    ReverbOutput output;
    float samplesPerMillisecond = 48.0f;
};
} // namespace cyfrin
