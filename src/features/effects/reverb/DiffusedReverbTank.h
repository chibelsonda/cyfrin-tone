#pragma once

#include "core/dsp/DelayLine.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
/// Stereo late reverberation built from input diffusion and an eight-line feedback network.
class DiffusedReverbTank
{
public:
    using DiffusionTimes = std::array<float, 4>;
    using DelayTimes = std::array<float, 8>;

    /**
     * @brief Allocate the delay histories and prepare the modulation voices.
     * @param sampleRate Processing rate in Hz.
     * @param diffusionTimes Base diffuser lengths in ms.
     * @param delayTimes Base feedback line lengths in ms.
     * @param maximumModulationMilliseconds Largest modulation excursion in ms.
     */
    void prepare(double sampleRate, DiffusionTimes diffusionTimes, DelayTimes delayTimes,
                 float maximumModulationMilliseconds = 0.35f);
    /// Discard the existing reverb tail without freeing the prepared histories.
    void reset() noexcept;
    /**
     * @brief Update decay and damping for the scaled tank geometry.
     * @param scale Dimensionless multiplier for line lengths.
     * @param rt60 Nominal 60 dB decay time in seconds.
     * @param diffusionPercent Input diffusion amount in percent.
     * @param modulationPercent Modulation amount in percent.
     * @param dampingHz Feedback low-pass cutoff in Hz.
     * @param immediate Apply smoothed values immediately when true.
     */
    void configure(float scale, float rt60, float diffusionPercent, float modulationPercent, float dampingHz,
                   bool immediate) noexcept;
    /// Advance the diffuser and feedback network by one frame at the given length scale and return the wet signal.
    Stereo process(Stereo input, float scale) noexcept;

private:
    std::array<DelayLine, 4> diffusers;
    std::array<DelayLine, 8> lines;
    DiffusionTimes diffuserTimes {};
    DelayTimes tankTimes {};
    std::array<OnePole, 8> damping, dc;
    std::array<Smoother, 8> decay;
    StereoLfo slowMotion, fastMotion;
    Smoother diffusion, modulation, dampingCoefficient;
    float dcCoefficient = 0.0f, samplesPerMillisecond = 48.0f, maximumModulation = 0.35f;
    double rate = 48000.0;
};
} // namespace cyfrin
