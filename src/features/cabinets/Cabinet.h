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
/**
 * @brief Convolves each channel with a prepared cabinet or microphone response.
 *
 * The optional second microphone adds another convolution path with relative
 * timing, polarity and blend. An optional room response adds an independent
 * reflection return. Prepare responses at the render rate before publication.
 * process() uses already allocated histories.
 */
class Cabinet
{
public:
    /**
     * @brief Prepare partitioned convolution for the supplied microphone responses.
     * @param rate Processing sample rate in Hz.
     * @param impulse Primary response at the processing rate.
     * @param blendImpulse Optional secondary response at the processing rate.
     * @param mode Partition and response-length selection.
     * @param roomImpulse Optional reflection-only response at the processing rate.
     * @pre Allocate off the audio callback before publishing the cabinet.
     */
    void prepare(double rate, std::span<const float> impulse, std::span<const float> blendImpulse = {},
                 CabinetConvolution mode = CabinetConvolution::standard, std::span<const float> roomImpulse = {});
    /// Set cutoff, pan, level, microphone blend, and room return from the rig snapshot.
    void configure(const Values& values, bool immediate) noexcept;
    /// Convolve one stereo frame, apply the return filters, and respect the selected output channel layout.
    Stereo process(Stereo samples, bool stereoOutput = true) noexcept;
private:
    using Convolution = std::variant<Convolver, LowLatencyConvolver>;
    /// Construct the convolution variant for the selected partition mode and prepare the impulse.
    static void prepareConvolution(Convolution& convolution, std::span<const float> impulse, CabinetConvolution mode);
    /// Dispatch one mono sample through the currently prepared convolution variant.
    template<class PreparedConvolution>
    static float convolve(PreparedConvolution& convolution, float input) noexcept;

    /// Prepared primary and secondary microphone paths for a cabinet bank.
    struct MicrophonePair
    {
        std::array<Convolution, 2> second;
        std::array<DelayLine, 2> firstHistory, secondHistory;
        DelayTapCrossfade timing;
    };

    /// Prepared reflection path with independent per-channel history and smoothed linear gain.
    struct RoomReturn
    {
        using Standard = PartitionedConvolver<Convolver::partitionSize, true>;
        using LowLatency = PartitionedConvolver<LowLatencyConvolver::partitionSize, true>;

        /// Prepare shared response spectra and separate channel histories outside the callback.
        void prepare(double rate, std::span<const float> impulse, CabinetConvolution mode);
        /// Discard old histories and stagger the channel FFT boundaries without changing the delay.
        void reset() noexcept;

        std::array<std::variant<Standard, LowLatency>, 2> convolvers;
        Smoother gain;
    };

    std::array<Convolution, 2> convolvers;
    std::optional<MicrophonePair> pair;
    std::optional<RoomReturn> room;
    std::array<OnePole, 2> low, high;
    Smoother lowCoefficient, highCoefficient, micBlend, micPolarity, outputGain, outputPan;
    double rate = 48000;
};
} // namespace cyfrin
