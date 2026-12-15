#pragma once

#include "core/dsp/DelayLine.h"
#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
/// Octave-up generator used inside recirculating delay and reverb paths.
class OctaveUp
{
public:
    /// Allocate the pitch shifter for a processing sample rate in Hz before audio starts.
    void prepare(double sampleRate);
    /// Clear any audio retained by the shifting stages.
    void reset() noexcept;
    /// Consume one stereo frame and return the octave-up component.
    Stereo process(Stereo input) noexcept;

private:
    std::array<DelayLine, 2> lines;
    std::array<std::array<OnePole, 3>, 2> filters;
    std::size_t halfWindow = 1, phase = 0;
    float coefficient = 0;
};
} // namespace cyfrin
