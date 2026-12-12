#pragma once

#include "core/dsp/DspPrimitives.h"
#include "core/dsp/DelayLine.h"
#include "core/dsp/DelayTapCrossfade.h"
#include "features/cabinets/CabinetConvolution.h"

#include <optional>
#include <span>
#include <variant>

namespace cyfrin
{
class Cabinet
{
public:
    void prepare(double rate, std::span<const float> impulse, std::span<const float> blendImpulse = {},
                 CabinetConvolution mode = CabinetConvolution::standard);
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo samples, bool stereoOutput = true) noexcept;
private:
    using Convolution = std::variant<Convolver, LowLatencyConvolver>;
    static void prepareConvolution(Convolution& convolution, std::span<const float> impulse, CabinetConvolution mode);
    static float convolve(Convolution& convolution, float input) noexcept;

    struct MicrophonePair
    {
        std::array<Convolution, 2> second;
        std::array<DelayLine, 2> firstHistory, secondHistory;
        DelayTapCrossfade timing;
    };

    std::array<Convolution, 2> convolvers;
    std::optional<MicrophonePair> pair;
    std::array<OnePole, 2> low, high;
    Smoother lowCoefficient, highCoefficient, micBlend, micPolarity, outputGain, outputPan;
    double rate = 48000;
};
} // namespace cyfrin
