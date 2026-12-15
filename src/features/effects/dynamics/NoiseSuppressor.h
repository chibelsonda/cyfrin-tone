#pragma once

#include "core/dsp/ResonantStage.h"
#include "core/dsp/StereoPeakEnvelope.h"

namespace cyfrin
{
/**
 * @brief Noise control with mains filtering and signal-dependent high-frequency attenuation.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class NoiseSuppressor
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param rate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double rate) noexcept;
    /**
     * @brief Update hum setting, hiss amount, detector cutoff, and floor.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Apply the hum filter and smoothly attenuate the high-frequency component.
     * @param samples One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo samples) noexcept;
    float hissReduction() const noexcept { return attenuation.value; }

private:
    struct Notch
    {
        ResonantStage stage;
        double frequency = 0.0, damping = 1.0;
    };

    std::array<std::array<Notch, 3>, 2> humFilters {};
    std::array<Smoother, 2> humMix {};
    std::array<StateVariableFilter<float>, 2> hissFilters {};
    StereoPeakEnvelope detector;
    OnePole attenuation;
    Smoother hiss, floor, cutoff;
    double sampleRate = 48000.0;
    float openCoefficient = 0.0f, closeCoefficient = 0.0f;
};
} // namespace cyfrin
