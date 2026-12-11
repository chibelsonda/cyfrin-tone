#pragma once

#include "core/dsp/ResonantStage.h"
#include "core/dsp/StereoPeakEnvelope.h"

namespace cyfrin
{
class EnvelopeFilter
{
public:
    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;
    float cutoff() const noexcept;

private:
    static constexpr float minimumHz = 31.25f;
    static constexpr int octaveSpan = 8;
    static constexpr int pointsPerOctave = 32;
    ResonantStage stage;
    std::array<double, octaveSpan * pointsPerOctave + 1> warpedCutoffs {};
    StereoPeakEnvelope envelope;
    Smoother centreOctave, depth, damping, sensitivity, sweep, low, band;
    float currentOctave = 0.0f, previousCutoff = 0.0f;
};
} // namespace cyfrin
