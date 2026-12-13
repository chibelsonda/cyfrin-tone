#pragma once

#include "core/dsp/StereoPeakEnvelope.h"

namespace cyfrin
{
class MonophonicPitchTracker
{
public:
    struct Reading
    {
        float hertz, level;
    };

    void prepare(double sampleRate) noexcept;
    Reading process(float input) noexcept;

private:
    static constexpr double maximumTrackingRate = 6000.0;
    static constexpr float minimumPitch = 36.0f, maximumPitch = 1400.0f;
    static constexpr auto historySize = static_cast<std::size_t>(maximumTrackingRate / minimumPitch) + 4;
    float estimatePitch() const noexcept;

    std::array<float, 2 * historySize> history {};
    std::array<float, historySize> errors {};
    std::array<OnePole, 3> trackingLow;
    OnePole dc;
    StereoPeakEnvelope amplitude;
    double trackingRate = 6000.0;
    float pitch = 0.0f, dcCoefficient = 0.0f, trackingCoefficient = 0.0f, differenceCoefficient = 0.0f;
    std::size_t writePosition = 0, firstLag = 4, lastLag = historySize - 1;
    int decimation = 8, analysisInterval = 18, decimationPhase = 0, analysisCountdown = 0;
    bool hasSignal = false;
};
} // namespace cyfrin
