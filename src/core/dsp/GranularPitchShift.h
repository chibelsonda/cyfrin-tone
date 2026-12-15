#pragma once

#include "core/dsp/ButterworthFilter.h"
#include "core/dsp/DelayLine.h"

namespace cyfrin
{
/// Overlap two pitch-shifted grains and align their stereo read positions to reduce discontinuities.
class GranularPitchShift
{
public:
    /**
     * @brief Allocate history for a bounded shift and prepare the anti-alias filter.
     * @param sampleRate Processing rate in Hz.
     * @param maximumAgeStep Maximum magnitude of the history-age increment per input sample.
     * @param cutoff Anti-alias filter cutoff in Hz.
     * @pre Allocate off the processing callback.
     */
    void prepare(double sampleRate, double maximumAgeStep, float cutoff);
    /// Set the playback-rate ratio. Unity uses the unshifted input. Immediate configuration restarts both grains.
    void configure(double ratio, bool immediate) noexcept;
    /// Write one frame and return the crossfaded grain output.
    Stereo process(Stereo input) noexcept;

private:
    /// Current sample age and age increment for a granular playback head.
    struct Grain
    {
        double age = 0.0;
        double step = 0.0;
    };

    /// Create a grain near the center of the history with enough room for its configured rate.
    Grain newGrain() const noexcept;
    /// Select a shared stereo read offset in samples by matching history near the old and new grains.
    double alignmentOffset(double nominal, double reference) const noexcept;
    /// Interpolate the selected grain or return the current input for the unity-grain path.
    Stereo read(Grain grain, Stereo input) const noexcept;

    std::array<DelayLine, 2> lines;
    ButterworthFilter<PassBand::low> bandLimit;
    Grain previous, current;
    double step = 0.0, centre = 0.0;
    std::size_t hop = 1, frame = 0;
    int searchRadius = 1, searchStride = 1, probeStride = 1;
};
} // namespace cyfrin
