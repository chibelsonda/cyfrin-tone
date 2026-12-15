#pragma once

#include "features/effects/dynamics/GateDynamics.h"

namespace cyfrin
{
/**
 * @brief Configurable gate with filtered detector, hysteresis, and optional external key.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class DetectorGate
{
public:
    /// Selects the parameter mapping and detection behavior of the gate variant.
    enum class Mode { standard, hard, studio, keyed };
    explicit DetectorGate(Mode gateMode) noexcept : mode(gateMode) {}
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate) noexcept;
    /**
     * @brief Update thresholds, timing, key source, detector mode, linking, and attenuation range.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Apply initial settings immediately when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Select and filter the detector key before applying gain to the supplied audio.
     * @param input Local stereo detector reference.
     * @param keys Available upstream and external detector feeds.
     * @param audio Stereo program frame that receives the computed gain.
     * @return The program frame after gating.
     */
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
