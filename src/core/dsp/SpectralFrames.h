#pragma once

#include "core/dsp/DspPrimitives.h"

#include <bit>
#include <complex>
#include <memory>
#include <span>
#include <vector>

namespace cyfrin
{
class SpectralFrames
{
protected:
    SpectralFrames();
    virtual ~SpectralFrames();

    using Complex = std::complex<float>;
    struct Band { Complex left, right; };
    struct Output { Stereo dry, wet; };
    static constexpr std::size_t latencyFor(double rate) noexcept { return analysisSize(rate) * 3 / 4; }
    void prepareFrames(double sampleRate);
    void resetFrames() noexcept;
    Output processFrame(Stereo input, bool analyse = true) noexcept;
    std::size_t inputBandCount() const noexcept { return inputBands; }
    std::size_t outputBandCount() const noexcept { return size; }
    std::size_t frameHop() const noexcept { return hop; }
    bool hasAnalysis() const noexcept { return analyseFrame; }
    float radiansPerBin() const noexcept;
    static float phaseAdvance(const Band& current, const Band& previous, float expected) noexcept;
    static void findPeaks(std::span<const Band> bands, std::span<float> energy, std::vector<int>& peaks) noexcept;

private:
    struct Transform;
    static constexpr std::size_t analysisSize(double rate) noexcept
    {
        return std::bit_ceil(static_cast<std::size_t>(rate / 12.0));
    }

    virtual void frameStarted() noexcept {}
    virtual bool renderSpectrum(std::span<Band> bands) noexcept = 0;
    void beginFrame(bool analyse) noexcept;
    void advanceFrame() noexcept;
    bool renderBands() noexcept;
    void overlap() noexcept;

    std::vector<Stereo> history, output;
    std::vector<float> window, synthesisWindow;
    std::unique_ptr<Transform> transform;
    std::vector<Complex> spectrum;
    std::vector<Band> bands;
    std::size_t size = 0, hop = 0, sourceStart = 0, inputMask = 0, transformMask = 0, inputBands = 0;
    std::size_t position = 0, outputStart = 0, elapsed = 0, work = 0, transformWork = 0;
    bool pending = false, analyseFrame = true;
};
} // namespace cyfrin
