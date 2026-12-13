#pragma once

#include "core/dsp/PeakingStage.h"
#include "core/dsp/ResonantStage.h"

namespace cyfrin
{
class ToneStackEqualizer
{
public:
    struct Controls
    {
        float bass, middle, treble;
        bool operator==(const Controls&) const = default;
    };

    struct Response
    {
        ResonantResponse bass, treble;
        PeakingStage::Response middle;
        double magnitudeDb(double rate, double frequency) const noexcept;
    };

    static Response response(double rate, Controls controls) noexcept;

    void prepare(double rate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    struct Shelf
    {
        ResonantStage stage;
        Smoother amplitude;
        double centre = 0.0;
    };

    Shelf bass, treble;
    PeakingStage middle;
};
} // namespace cyfrin
