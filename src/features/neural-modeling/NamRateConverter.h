#pragma once

#include "core/dsp/DspPrimitives.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace cyfrin
{
/**
 * @brief Convert stereo frames between the engine and native model clocks.
 * After each engine frame, drain all available capture inputs, submit one
 * inferred frame for each, then read the corresponding engine-rate output.
 * The processing owner advances both kernels after off-thread preparation.
 */
class NamRateConverter
{
    static constexpr int filterHalfWidth = 24;
    static constexpr int maxRateRatio = 9; // 192000 / 22050, rounded up.

public:
    static constexpr std::size_t maximumLatency = (2 * filterHalfWidth + 1) * maxRateRatio + 3;

    /**
     * @brief Prepare both directions of the resampling adapter and allocate its kernels.
     * @param playbackRate Engine sample rate in Hz between 22,050 and 192,000.
     * @param captureRate Native capture sample rate in Hz between 22,050 and 192,000.
     * @pre This runs off the processing callback.
     */
    NamRateConverter(double playbackRate, double captureRate);
    /// Return this adapter's delay in engine samples.
    std::size_t latency() const noexcept { return delay; }
    /// Append one engine-rate frame to the input kernel.
    void pushInput(Stereo input) noexcept;
    /// Advance the capture clock and return one input if the input FIR has enough history.
    std::optional<Stereo> nextCaptureFrame() noexcept;
    /// Append one native-rate model output after processing the corresponding inference input.
    void pushCaptureOutput(Stereo output) noexcept;
    /// Read the delayed engine-rate output after submitting all inference frames currently due.
    Stereo output() const noexcept;

private:
    /// Prepared polyphase interpolation coefficients and circular stereo sample history.
    class Kernel
    {
    public:
        /// Build the phase table for the given source-to-destination sample-rate ratio.
        explicit Kernel(double sourcePerDestination);
        int radius() const noexcept { return halfWidth; }
        void push(Stereo sample) noexcept;
        /// Interpolate at a fractional source-frame coordinate using history ending at the supplied latest frame.
        Stereo read(double sourcePosition, std::int64_t latestFrame) const noexcept;

    private:
        static constexpr int phases = 128;
        int halfWidth, taps, ringSize, writePosition = 0;
        std::vector<float> coefficients;
        std::vector<Stereo> history;
    };

    double hostPerCapture, capturePerHost;
    Kernel toCapture, toHost;
    double inputDelay;
    std::size_t delay;
    std::int64_t hostFrame = -1, captureFrame;
};
} // namespace cyfrin
