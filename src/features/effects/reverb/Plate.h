#pragma once

#include "features/effects/delay/CrossfadingStereoDelay.h"
#include "features/effects/modulation/StereoLfo.h"
#include "features/effects/reverb/ReverbOutput.h"

namespace cyfrin
{
/**
 * @brief Plate reverb with diffused excitation and a modulated late network.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class Plate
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
     * @brief Diffuse and modulate the tail before the shared return stage.
     * @param input One stereo frame in linear amplitude.
     * @param sendGain Normalized input send in [0, 1]. Zero lets the existing tail decay.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input, float sendGain = 1.0f) noexcept;

private:
    struct Tank
    {
        std::array<DelayLine, 2> diffusers;
        DelayLine modulated, late;
        OnePole damping, dc;
        Smoother decay;
    };

    CrossfadingStereoDelay preDelay;
    std::array<std::array<DelayLine, 4>, 2> inputDiffusers;
    std::array<Tank, 2> tanks;
    StereoLfo motion;
    Smoother size, diffusion, modulation, dampingCoefficient;
    ReverbOutput output;
    double rate = 48000.0;
    float samplesPerMillisecond = 48.0f, dcCoefficient = 0.0f;
};
} // namespace cyfrin
