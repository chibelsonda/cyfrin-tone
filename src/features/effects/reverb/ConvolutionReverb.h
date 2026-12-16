#pragma once

#include "core/dsp/Convolver.h"
#include "core/serialization/Wave.h"
#include "features/effects/delay/CrossfadingStereoDelay.h"
#include "features/effects/reverb/ReverbOutput.h"

namespace cyfrin
{
/**
 * @brief Impulse-response reverb with a synthesized chamber tail.
 *
 * Prepare before processing. One processing owner advances the instance state.
 * An idle copy shares immutable impulse spectra and owns independent processing storage.
 */
class ConvolutionReverb
{
    using EarlyConvolver = PartitionedConvolver<128, true>;
    using LateConvolver = PartitionedConvolver<1024>;

public:
    static constexpr unsigned maximumSeconds = 2;
    static constexpr std::size_t latency = EarlyConvolver::partitionSize;
    static constexpr std::size_t earlySamples = LateConvolver::partitionSize - latency;

    /**
     * @brief Build the impulse partitions and prepare the late chamber and return.
     * @param rate Processing sample rate in Hz.
     * @param impulse Prepared impulse response at the processing rate.
     * @pre Run off the audio callback before publishing the prepared instance.
     */
    void prepare(double rate, const Wave& impulse);
    /// Offset the partition phases by bank so long convolutions spread work across processing samples.
    void staggerPartitions(std::size_t bank, std::size_t banks) noexcept;
    /// Clear convolution and chamber history while keeping the prepared response.
    void reset() noexcept;
    /**
     * @brief Update predelay, size, decay, damping, diffusion, modulation, and return voicing.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Combine convolution and the chamber tail before shaping the wet return.
     * @param input One stereo frame in linear amplitude.
     * @param sendGain Normalized input send in [0, 1]. Zero lets the existing tail decay.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo input, float sendGain) noexcept;

private:
    /// Map decay to per-partition gains while keeping the prepared impulse unchanged.
    void updateDecay(float amount) noexcept;

    std::array<EarlyConvolver, 2> early;
    std::array<LateConvolver, 2> late;
    CrossfadingStereoDelay preDelay;
    std::array<DelayLine, 2> diffusers;
    std::array<OnePole, 2> dampers;
    Smoother decay, size, damping, diffusion, modulation;
    ReverbOutput output;
    double rate = 48000.0;
    float samplesPerMillisecond = 48.0f;
    float decayTimeScale = 1.0f;
    float phase = 0.0f;
    std::size_t untilDecayUpdate = 0;
    std::array<std::size_t, 2> earlyPhase {}, latePhase {};
    bool hasLateResponse = false;
};

Wave chamberImpulse(double rate);
} // namespace cyfrin
