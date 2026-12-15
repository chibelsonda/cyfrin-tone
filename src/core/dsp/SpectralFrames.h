#pragma once

#include "core/dsp/DspPrimitives.h"

#include <bit>
#include <complex>
#include <memory>
#include <span>
#include <vector>

namespace cyfrin
{
/// Shared stereo short-time transform and overlap-add engine for spectral effects. Preparation owns storage allocation and the audio callback advances bounded work across frames.
class SpectralFrames
{
protected:
    SpectralFrames();
    virtual ~SpectralFrames();

    using Complex = std::complex<float>;
    /// Complex coefficients in left and right channels for the same frequency bin.
    struct Band { Complex left, right; };
    /// A reconstructed wet frame and its latency-aligned dry reference.
    struct Output { Stereo dry, wet; };
    /// Return the aligned reference delay in samples for the given sample rate in Hz.
    static constexpr std::size_t latencyFor(double rate) noexcept { return analysisSize(rate) * 3 / 4; }
    /// Allocate analysis, output, and transform storage off the processing callback for a sample rate in Hz.
    void prepareFrames(double sampleRate);
    /// Clear analysis and synthesis histories and reset pending frame work.
    void resetFrames() noexcept;
    /// Consume a stereo frame and return the aligned streams. The analyse flag controls whether new analysis is requested.
    Output processFrame(Stereo input, bool analyse = true) noexcept;
    std::size_t inputBandCount() const noexcept { return inputBands; }
    std::size_t outputBandCount() const noexcept { return size; }
    std::size_t frameHop() const noexcept { return hop; }
    bool hasAnalysis() const noexcept { return analyseFrame; }
    /// Return the phase advance in radians per frequency bin per transform hop.
    float radiansPerBin() const noexcept;
    /// Unwrap the phase difference nearest the expected hop advance, in radians.
    static float phaseAdvance(const Band& current, const Band& previous, float expected) noexcept;
    /// Find spectral peaks from summed stereo energy using caller-owned energy and peak buffers. Reserve peak capacity before calling from the audio thread.
    static void findPeaks(std::span<const Band> bands, std::span<float> energy, std::vector<int>& peaks) noexcept;

private:
    struct Transform;
    /// Choose a power-of-two frame length from the sample rate in Hz.
    static constexpr std::size_t analysisSize(double rate) noexcept
    {
        return std::bit_ceil(static_cast<std::size_t>(rate / 12.0));
    }

    /// Notify derived effects at a frame boundary so they can snapshot controls for this frame.
    virtual void frameStarted() noexcept {}
    /// Let the derived effect replace the synthesis bands. Return true when output should be reconstructed.
    virtual bool renderSpectrum(std::span<Band> bands) noexcept = 0;
    /// Set up the next analysis and its output position without allocating.
    void beginFrame(bool analyse) noexcept;
    /// Spend the current sample's share of the transform and synthesis workload.
    void advanceFrame() noexcept;
    /// Pass the spectral data to the derived effect and initialize the synthesis transform when requested.
    bool renderBands() noexcept;
    /// Window the inverse transform and sum it into the output ring.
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
