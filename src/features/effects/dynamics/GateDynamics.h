#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
inline float detectorLevelDb(float level) noexcept
{
    return 20.0f * std::log10(std::max(level, 1.0e-9f));
}

inline float expansionReduction(float belowThreshold, float ratio, float knee, float range) noexcept
{
    const auto overage = knee > 0.0f ? softKneeOverage(belowThreshold, 0.5f * knee)
                                    : std::max(0.0f, belowThreshold);
    return std::min(range, (ratio - 1.0f) * overage);
}

enum class GateKeySource : unsigned { local, dry, split, external };
constexpr auto gateKeySourceCount = static_cast<std::size_t>(GateKeySource::external) + 1;

struct GateKeys
{
    Stereo dry {}, split {}, external {};
    bool splitAvailable = false, externalAvailable = false;
};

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

class GateHold
{
public:
    bool update(bool aboveOpening, bool belowClosing, unsigned holdSamples) noexcept;
    bool active() const noexcept { return open; }

private:
    unsigned quietSamples = 0;
    bool open = false;
};

class GateGain
{
public:
    float process(float target, float attack, float release) noexcept;
    float reductionDb() const noexcept { return -detectorLevelDb(gain.value); }

private:
    OnePole gain { 1.0f };
    bool initialized = false;
};

class GateDetector
{
public:
    Stereo process(Stereo key, float averaging, float peakRelease, float highPass, float lowPass, bool rms) noexcept;

private:
    struct Channel
    {
        OnePole highPass, lowPass, power;
        float peak = 0.0f;
    };
    std::array<Channel, 2> channels {};
};

class NoiseFloor
{
public:
    void process(float levelDb, bool learn, bool freeze, bool quiet, float adaptiveRate, float learnRate) noexcept;
    float estimate() const noexcept { return static_cast<float>(floor); }

private:
    double floor = -72.0, learned = -72.0;
};
} // namespace cyfrin
