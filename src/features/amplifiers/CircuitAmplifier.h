#pragma once

#include "features/amplifiers/AcousticPreamplifier.h"
#include "features/amplifiers/AmpModel.h"
#include "features/amplifiers/BassAmplifier.h"
#include "features/amplifiers/BlackPanelAmplifier.h"
#include "features/amplifiers/BoutiqueBluesAmplifier.h"
#include "features/amplifiers/BoutiqueMelodicLeadAmplifier.h"
#include "features/amplifiers/ClassAAmplifier.h"
#include "features/amplifiers/ClassicRockAmplifier.h"
#include "features/amplifiers/HotRoddedLeadAmplifier.h"
#include "features/amplifiers/JazzCleanAmplifier.h"
#include "features/amplifiers/ModernGainAmplifier.h"
#include "features/amplifiers/ProgressiveMetalAmplifier.h"
#include "features/amplifiers/RedvaleAmplifier.h"
#include "features/amplifiers/TweedAmplifier.h"
#include "features/amplifiers/ValveAmplifier.h"
#include "features/amplifiers/VintageCleanAmplifier.h"
#include "features/amplifiers/VintageCrunchAmplifier.h"

#include <tuple>

namespace cyfrin
{
/**
 * @brief Holds the circuit models and prepared oversampling modes for one amplifier slot.
 *
 * Model and mode changes ramp weights on the processing thread. Each ratio owns
 * its filters and supply history, and all ratios share the same dry alignment.
 */
class CircuitAmplifier
{
public:
    /// Prepare all models and ratios at the engine sample rate in Hz before playback.
    void prepare(double rate) noexcept;
    /// Update model and oversampling targets without rebuilding filters during playback.
    void configure(const Values& values, bool immediate) noexcept;
    /// Evaluate the contributing circuits and sum their weighted outputs for one stereo frame.
    Stereo process(Stereo input) noexcept;

private:
    /// All model voices and their transition state for a single prepared ratio.
    struct Bank
    {
        /// Prepare the model histories and mixer for this ratio and base rate in Hz.
        void prepare(double rate, OversamplingMode mode) noexcept;
        /// Set the model ramps, clearing stale histories when this bank returns from silence.
        void configure(const Values& values, bool immediate, bool resetHistory) noexcept;
        /// Render any fading models into one latency-aligned stereo frame.
        Stereo process(Stereo input) noexcept;

        template<class Visit>
        /// Visit circuits in model identifier order so each can use its associated weight.
        void forEachCircuit(Visit visit) noexcept
        {
            std::apply([&](auto&... circuit)
            {
                std::size_t i = 0;
                (visit(circuit, i++), ...);
            }, circuits);
        }

        std::tuple<ValveAmplifier, VintageCleanAmplifier, BlackPanelAmplifier, TweedAmplifier,
                   ModernGainAmplifier, ClassAAmplifier, VintageCrunchAmplifier, ClassicRockAmplifier,
                   HotRoddedLeadAmplifier, BoutiqueBluesAmplifier, BoutiqueMelodicLeadAmplifier, ProgressiveMetalAmplifier,
                   JazzCleanAmplifier, AcousticPreamplifier, BassAmplifier, RedvaleAmplifier> circuits;
        static_assert(std::tuple_size_v<decltype(circuits)> == ampModelNames.size());
        std::array<Smoother, ampModelNames.size()> weights {};
        std::size_t selectedModel = index(AmpModel::vesper);
    };

    std::array<Bank, oversamplingChoices.size()> banks;
    std::array<Smoother, oversamplingChoices.size()> modeWeights {};
};
} // namespace cyfrin
