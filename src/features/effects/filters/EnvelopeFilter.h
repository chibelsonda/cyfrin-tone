#pragma once

#include "core/dsp/ResonantStage.h"
#include "core/dsp/StereoPeakEnvelope.h"

namespace cyfrin
{
/**
 * @brief Envelope-controlled filter with selectable response and resonance.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class EnvelopeFilter
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param rate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double rate) noexcept;
    /**
     * @brief Update cutoff, sensitivity, sweep depth, mode, resonance, attack, and release.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Track the envelope and move the filter cutoff with the detected level.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;
    float cutoff() const noexcept;

private:
    static constexpr float minimumHz = 31.25f;
    static constexpr int octaveSpan = 8;
    static constexpr int pointsPerOctave = 32;
    ResonantStage stage;
    std::array<double, octaveSpan * pointsPerOctave + 1> warpedCutoffs {};
    StereoPeakEnvelope envelope;
    Smoother centreOctave, depth, damping, sensitivity, sweep, low, band;
    float currentOctave = 0.0f, previousCutoff = 0.0f;
};
} // namespace cyfrin
