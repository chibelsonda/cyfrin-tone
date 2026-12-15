#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
/// Convert linear amplitude to dBFS with a -180 dBFS floor.
inline float detectorLevelDb(float level) noexcept
{
    return 20.0f * std::log10(std::max(level, 1.0e-9f));
}

/// Compute the positive dB reduction below threshold using a soft knee and maximum attenuation range.
inline float expansionReduction(float belowThreshold, float ratio, float knee, float range) noexcept
{
    const auto overage = knee > 0.0f ? softKneeOverage(belowThreshold, 0.5f * knee)
                                    : std::max(0.0f, belowThreshold);
    return std::min(range, (ratio - 1.0f) * overage);
}

/// Select the detector from local, dry guitar, split input, or external sidechain signal.
enum class GateKeySource : unsigned { local, dry, split, external };
constexpr auto gateKeySourceCount = static_cast<std::size_t>(GateKeySource::external) + 1;

/// Aligned upstream key frames and availability flags for optional feeds.
struct GateKeys
{
    Stereo dry {}, split {}, external {};
    bool splitAvailable = false, externalAvailable = false;
};

/// Gate telemetry containing level and thresholds in dBFS and attenuation in dB.
struct GateReadings
{
    float detectorDb = -180.0f;
    float openingDb = -90.0f;
    float closingDb = -90.0f;
    float gainReductionDb = 0.0f;
    float noiseFloorDb = -180.0f;
    bool open = false;
    GateKeySource keySource = GateKeySource::local;
    bool keyAvailable = true;
};

/// Hysteretic gate state with consecutive quiet samples required before closing.
class GateHold
{
public:
    /// Apply the opening and closing threshold decisions and return the current gate state. Hold duration is in samples.
    bool update(bool aboveOpening, bool belowClosing, unsigned holdSamples) noexcept;
    bool active() const noexcept { return open; }

private:
    unsigned quietSamples = 0;
    bool open = false;
};

/// Gain ramp that smooths a gate's attenuation separately from the detector.
class GateGain
{
public:
    /// Apply attack when the gate is opening and release when it closes, using the supplied per-sample weights.
    float process(float target, float attack, float release) noexcept;
    float reductionDb() const noexcept { return -detectorLevelDb(gain.value); }

private:
    OnePole gain { 1.0f };
    bool initialized = false;
};

/// Stereo-linked processing inputs for filtered peak or RMS gate detection.
class GateDetector
{
public:
    /// Filter the key and update each channel's peak or RMS reading. Time and filter arguments are per-sample weights.
    Stereo process(Stereo key, float averaging, float peakRelease, float highPass, float lowPass, bool rms) noexcept;

private:
    struct Channel
    {
        OnePole highPass, lowPass, power;
        float peak = 0.0f;
    };
    std::array<Channel, 2> channels {};
};

/// Adaptive dBFS floor estimate with faster updates while learning.
class NoiseFloor
{
public:
    /// Update the floor from detector level in dBFS while respecting learn, freeze, and quiet flags.
    void process(float levelDb, bool learn, bool freeze, bool quiet, float adaptiveRate, float learnRate) noexcept;
    float estimate() const noexcept { return static_cast<float>(floor); }

private:
    double floor = -72.0, learned = -72.0;
};
} // namespace cyfrin
