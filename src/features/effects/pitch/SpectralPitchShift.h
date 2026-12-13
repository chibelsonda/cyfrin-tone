#pragma once

#include "core/dsp/SpectralFrames.h"

namespace cyfrin
{
class SpectralPitchShift final : private SpectralFrames
{
public:
    using SpectralFrames::latencyFor;
    using SpectralFrames::Output;
    void prepare(double sampleRate);
    void reset() noexcept;
    Output process(Stereo input, float ratio) noexcept;

private:
    void frameStarted() noexcept override { frameRatio = nextRatio; }
    bool renderSpectrum(std::span<Band> bands) noexcept override;
    Complex previousRotation(int peak) const noexcept;

    std::vector<float> energy;
    std::vector<Complex> rotation, lastRotation;
    std::vector<Band> lastBands, shifted;
    std::vector<int> peaks;
    float nextRatio = 1.0f, frameRatio = 1.0f;
};
} // namespace cyfrin
