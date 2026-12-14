#pragma once

#include "features/effects/dynamics/GateDynamics.h"

namespace cyfrin
{
class QuietSpectrum
{
public:
    void prepare(double sampleRate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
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
