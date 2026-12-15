#pragma once

#include "features/effects/delay/CrossfadingStereoDelay.h"
#include "features/effects/reverb/DiffusedReverbTank.h"
#include "features/effects/reverb/ReverbOutput.h"
#include "features/effects/reverb/StereoRoomReflections.h"

namespace cyfrin
{
/**
 * @brief Large-space reverb with distinct early reflections and a diffuse late field.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class Cathedral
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
     * @brief Update predelay, size, RT60, diffusion, damping, modulation, and return voicing.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Combine room reflections with the diffuse tail after predelay.
     * @param input One stereo frame in linear amplitude.
     * @param sendGain Normalized input send in [0, 1]. Zero lets the existing tail decay.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input, float sendGain = 1.0f) noexcept;

private:
    CrossfadingStereoDelay preDelay;
    StereoRoomReflections reflections;
    DiffusedReverbTank tank;
    Smoother size;
    ReverbOutput output;
    float samplesPerMillisecond = 48.0f;
};
} // namespace cyfrin
