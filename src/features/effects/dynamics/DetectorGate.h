#pragma once

#include "features/effects/dynamics/GateDynamics.h"

namespace cyfrin
{
class DetectorGate
{
public:
    enum class Mode { standard, hard, studio, keyed };
    explicit DetectorGate(Mode gateMode) noexcept : mode(gateMode) {}
    void prepare(double sampleRate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input, const GateKeys& keys, Stereo audio) noexcept;
    Stereo process(Stereo input) noexcept { return process(input, {}, input); }
    GateReadings readings() const noexcept;

private:
    struct Channel
    {
        GateHold hold;
        GateGain gain;
    };
    Mode mode;
    GateDetector detector;
    // Track all three envelopes so changing stereo link can crossfade without resetting a detector.
    Channel linked;
    std::array<Channel, 2> independent {};
    Smoother opening, closing, attenuation, highPass, lowPass, keyGain, linkBlend;
    std::array<Smoother, gateKeySourceCount> keyBlend {};
    GateKeySource keySource = GateKeySource::local;
    bool keyAvailable = true;
    double rate = 48000.0;
    float detectorPeak = 0.0f, peakRetention = 0.0f, averaging = 0.0f, attack = 0.0f, release = 0.0f;
    float lastOpening = 0.0f, lastClosing = 0.0f, lastGain = 1.0f;
    unsigned holdSamples = 0;
    bool rms = false;
};
} // namespace cyfrin
