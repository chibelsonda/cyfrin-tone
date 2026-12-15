#pragma once

#include "core/dsp/StereoPeakEnvelope.h"

namespace cyfrin
{
/// Streaming estimator for a single dominant pitch, using bounded sample history and a staged analysis cadence.
class MonophonicPitchTracker
{
public:
    /// Most recent estimate returned to the caller with its input-level reading.
    struct Reading
    {
        float hertz, level;
    };

    /// Initialize the tracker for the sample rate in Hz and clear acquisition history.
    void prepare(double sampleRate) noexcept;
    /// Consume one mono sample in linear amplitude and return the latest available estimate.
    Reading process(float input) noexcept;

private:
    static constexpr double maximumTrackingRate = 6000.0;
    static constexpr float minimumPitch = 36.0f, maximumPitch = 1400.0f;
    static constexpr auto historySize = static_cast<std::size_t>(maximumTrackingRate / minimumPitch) + 4;
    /// Find the first suitable minimum of the normalized period error and interpolate it in Hz. Return zero without a valid estimate.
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
