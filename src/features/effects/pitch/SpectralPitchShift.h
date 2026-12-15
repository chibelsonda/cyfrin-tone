#pragma once

#include "core/dsp/SpectralFrames.h"

namespace cyfrin
{
/**
 * @brief Short-time spectral shifter with phase tracking across frames.
 *
 * Prepare before processing. One processing owner advances the instance state.
 */
class SpectralPitchShift final : private SpectralFrames
{
public:
    using SpectralFrames::latencyFor;
    using SpectralFrames::Output;
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate);
    /// Clear analysis, synthesis, and phase tracking for a fresh stream.
    void reset() noexcept;
    /**
     * @brief Return the spectral output and its aligned dry reference.
     * @param input One stereo frame in linear amplitude.
     * @param ratio Target frequency multiplier. Unity preserves pitch.
     * @return The shifted frame and latency-aligned dry frame.
     */
    Output process(Stereo input, float ratio) noexcept;

private:
    void frameStarted() noexcept override { frameRatio = nextRatio; }
    /// Shift active bins by the frame's ratio while tracking peak rotation across adjacent analysis frames.
    bool renderSpectrum(std::span<Band> bands) noexcept override;
    /// Recover the phase rotation associated with a nearby peak in the previous frame.
    Complex previousRotation(int peak) const noexcept;

    std::vector<float> energy;
    std::vector<Complex> rotation, lastRotation;
    std::vector<Band> lastBands, shifted;
    std::vector<int> peaks;
    float nextRatio = 1.0f, frameRatio = 1.0f;
};
} // namespace cyfrin
