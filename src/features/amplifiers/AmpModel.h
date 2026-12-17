#pragma once

#include "core/parameters/Preset.h"

#include <array>
#include <cstddef>
#include <utility>

namespace cyfrin
{
/// Stable amplifier choices shared by the rig state, editor, and host automation.
enum class AmpModel
{
    vesper, harbor, sterling, fieldnote, ironwake, crownline, rookwell, northwick,
    loxley, juniper, orison, strata, marlow, alder, trestle, redvale
};
inline constexpr std::array ampModelNames { "Vesper 50", "Harbor 40", "Sterling 65", "Fieldnote 25",
                                           "Ironwake 100", "Crownline 30", "Rookwell 45", "Northwick 80", "Loxley 90",
                                           "Juniper 35", "Orison 55", "Strata 120", "Marlow 80", "Alder DI", "Trestle 300",
                                           "Redvale 100" };
inline constexpr std::array ampModelControls {
    std::pair { Param::ampDepth, AmpModel::vesper }, std::pair { Param::ampHeadroom, AmpModel::harbor },
    std::pair { Param::ampBright, AmpModel::sterling }, std::pair { Param::ampBias, AmpModel::fieldnote },
    std::pair { Param::ampResonance, AmpModel::ironwake }, std::pair { Param::ampTight, AmpModel::ironwake },
    std::pair { Param::ampCut, AmpModel::crownline }, std::pair { Param::ampChime, AmpModel::crownline },
    std::pair { Param::ampChannelMix, AmpModel::rookwell }, std::pair { Param::ampBoost, AmpModel::rookwell },
    std::pair { Param::ampDamping, AmpModel::northwick }, std::pair { Param::ampLead, AmpModel::northwick },
    std::pair { Param::ampFocus, AmpModel::loxley }, std::pair { Param::ampCascade, AmpModel::loxley },
    std::pair { Param::ampBloom, AmpModel::juniper }, std::pair { Param::ampFat, AmpModel::juniper },
    std::pair { Param::ampSustain, AmpModel::orison }, std::pair { Param::ampSilk, AmpModel::orison },
    std::pair { Param::ampLowDrive, AmpModel::strata }, std::pair { Param::ampContour, AmpModel::strata },
    std::pair { Param::ampWarmth, AmpModel::marlow }, std::pair { Param::ampPad, AmpModel::marlow },
    std::pair { Param::ampNotchFrequency, AmpModel::alder }, std::pair { Param::ampNotch, AmpModel::alder },
    std::pair { Param::ampDriveBlend, AmpModel::trestle }, std::pair { Param::ampDeep, AmpModel::trestle },
    std::pair { Param::redvaleNormalGain, AmpModel::redvale }, std::pair { Param::redvaleNormalMaster, AmpModel::redvale },
    std::pair { Param::redvaleOverdrive, AmpModel::redvale }, std::pair { Param::redvaleBright, AmpModel::redvale },
    std::pair { Param::redvaleCrunch, AmpModel::redvale }, std::pair { Param::redvaleStandby, AmpModel::redvale }
};
static_assert([]
{
    std::array<bool, parameterCount> registered {};
    for (const auto& [control, model] : ampModelControls)
        if (std::exchange(registered[index(control)], true))
            return false;
    return true;
}(), "A shared control must appear only once in the host and preset parameter registry");

/// Check whether a registered model control is shown, including shared Depth on Redvale.
constexpr bool ampModelUsesControl(const std::pair<Param, AmpModel>& binding, AmpModel model) noexcept
{
    return binding.second == model || (binding.first == Param::ampDepth && model == AmpModel::redvale);
}
constexpr auto index(AmpModel model) noexcept { return static_cast<std::size_t>(model); }
/// Snap the normalized host automation value to the closest supported amplifier choice.
constexpr AmpModel ampModelFor(float value) noexcept
{
    for (auto model = ampModelNames.size() - 1; model > 0; --model)
        if (value >= static_cast<float>(model) - 0.5f)
            return static_cast<AmpModel>(model);
    return AmpModel::vesper;
}
} // namespace cyfrin
