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
#include "features/amplifiers/TweedAmplifier.h"
#include "features/amplifiers/ValveAmplifier.h"
#include "features/amplifiers/VintageCleanAmplifier.h"
#include "features/amplifiers/VintageCrunchAmplifier.h"

#include <tuple>

namespace cyfrin
{
/**
 * @brief Holds all circuit models for a single amplifier slot.
 *
 * Model changes ramp weights for the old and new circuits. A dormant circuit
 * resets before it is brought back into the mix, so stale filter and supply
 * history cannot affect its initial response.
 */
class CircuitAmplifier
{
public:
    /// Prepare every circuit at the engine sample rate in Hz so future model changes need no allocation.
    void prepare(double rate) noexcept;
    /// Update the selected model and parameter ramps. A dormant model is reset before its weight increases.
    void configure(const Values& values, bool immediate) noexcept;
    /// Evaluate the contributing circuits and sum their weighted outputs for one stereo frame.
    Stereo process(Stereo input) noexcept;

private:
    template<class Visit>
    /// Visit circuits in model identifier order so each model can use its associated crossfade weight.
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
               JazzCleanAmplifier, AcousticPreamplifier, BassAmplifier> circuits;
    static_assert(std::tuple_size_v<decltype(circuits)> == ampModelNames.size());
    std::array<Smoother, ampModelNames.size()> weights {};
};
} // namespace cyfrin
