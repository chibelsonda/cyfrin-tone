#pragma once

#include "core/dsp/CausalOversampler.h"
#include "core/dsp/PeakingStage.h"

namespace cyfrin
{
/**
 * @brief Oversampled tape-style saturation with adjustable head bump and wear.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class TapeSaturation
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param rate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double rate) noexcept;
    /**
     * @brief Update drive, head bump, wear, and output level.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Apply the saturating tape stage and its frequency-dependent voicing.
     * @param samples One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo samples) noexcept;

private:
    struct Channel
    {
        OnePole inputCoupling, recordEmphasis, playbackLoss, outputCoupling;
        float remanence = 0.0f;
    };

    std::array<Channel, 2> channels {};
    CausalOversampler oversampler;
    PeakingStage headBump;
    Smoother drive, wear, level;
    double sampleRate = 48000.0;
    float inputCoefficient = 0.0f, emphasisCoefficient = 0.0f, outputCoefficient = 0.0f;
};
} // namespace cyfrin
