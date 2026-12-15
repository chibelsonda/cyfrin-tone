#pragma once

#include "core/dsp/PeakingStage.h"
#include "core/dsp/ResonantStage.h"

namespace cyfrin
{
/**
 * @brief Low, mid, and high tone-shaping network with a separate response model.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class ToneStackEqualizer
{
public:
    struct Controls
    {
        float bass, middle, treble;
        bool operator==(const Controls&) const = default;
    };

    struct Response
    {
        ResonantResponse bass, treble;
        PeakingStage::Response middle;
        double magnitudeDb(double rate, double frequency) const noexcept;
    };

    static Response response(double rate, Controls controls) noexcept;

    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param rate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double rate) noexcept;
    /**
     * @brief Update bass, middle, and treble.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Apply the configured tone-stack stages to both channels.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;

private:
    struct Shelf
    {
        ResonantStage stage;
        Smoother amplitude;
        double centre = 0.0;
    };

    Shelf bass, treble;
    PeakingStage middle;
};
} // namespace cyfrin
