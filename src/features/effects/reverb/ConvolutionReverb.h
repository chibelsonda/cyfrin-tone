#pragma once

#include "core/dsp/Convolver.h"
#include "core/serialization/Wave.h"
#include "features/effects/delay/CrossfadingStereoDelay.h"
#include "features/effects/reverb/ReverbOutput.h"

namespace cyfrin
{
class ConvolutionReverb
{
    using LateConvolver = PartitionedConvolver<1024>;

public:
    static constexpr unsigned maximumSeconds = 2;
    static constexpr std::size_t latency = Convolver::partitionSize;
    static constexpr std::size_t earlySamples = LateConvolver::partitionSize - latency;

    void prepare(double rate, const Wave& impulse);
    void staggerPartitions(std::size_t bank, std::size_t banks) noexcept;
    void reset() noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input, float sendGain) noexcept;

private:
    void updateDecay(float amount) noexcept;

    std::array<Convolver, 2> early;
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
