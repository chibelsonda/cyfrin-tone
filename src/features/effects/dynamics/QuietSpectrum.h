#pragma once

#include "features/effects/dynamics/GateDynamics.h"

namespace cyfrin
{
/**
 * @brief Spectral noise reduction with noise-floor learning and transient protection.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class QuietSpectrum
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate) noexcept;
    /**
     * @brief Update learning, freeze, reduction, sensitivity, smoothing, transient protection, tilt, and mix.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Apply initial settings immediately when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Estimate and attenuate noisy spectral bins while reconstructing aligned audio.
     * @param input One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input) noexcept;
    float reductionDb() const noexcept { return lastReduction; }
    float noiseFloorDb() const noexcept;

private:
    static constexpr std::size_t bands = 4;
    struct Band
    {
        NoiseFloor noise;
        OnePole fast, average, attenuation;
    };
    std::array<Band, bands> analysis {};
    std::array<std::array<OnePole, bands - 1>, 2> splits {};
    std::array<float, bands - 1> crossover {};
    Smoother reduction, mix, sensitivity, tilt, transients, minimum, cohesion;
    double rate = 48000.0;
    float fastTracking = 0.0f, avgTracking = 0.0f, learning = 0.0f, adaptation = 0.0f;
    float opening = 0.0f, closing = 0.0f, lastReduction = 0.0f;
    bool learn = false, freeze = false;
};
} // namespace cyfrin
