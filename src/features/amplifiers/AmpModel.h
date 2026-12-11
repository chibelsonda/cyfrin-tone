#pragma once

#include "core/parameters/Preset.h"

#include <array>
#include <cstddef>
#include <utility>

namespace cyfrin
{
enum class AmpModel { vesper, harbor, sterling, fieldnote, ironwake, crownline, rookwell, northwick, loxley };
inline constexpr std::array ampModelNames { "Vesper 50", "Harbor 40", "Sterling 65", "Fieldnote 25",
                                           "Ironwake 100", "Crownline 30", "Rookwell 45", "Northwick 80", "Loxley 90" };
inline constexpr std::array ampModelControls {
    std::pair { Param::ampDepth, AmpModel::vesper }, std::pair { Param::ampHeadroom, AmpModel::harbor },
    std::pair { Param::ampBright, AmpModel::sterling }, std::pair { Param::ampBias, AmpModel::fieldnote },
    std::pair { Param::ampResonance, AmpModel::ironwake }, std::pair { Param::ampTight, AmpModel::ironwake },
    std::pair { Param::ampCut, AmpModel::crownline }, std::pair { Param::ampChime, AmpModel::crownline },
    std::pair { Param::ampChannelMix, AmpModel::rookwell }, std::pair { Param::ampBoost, AmpModel::rookwell },
    std::pair { Param::ampDamping, AmpModel::northwick }, std::pair { Param::ampLead, AmpModel::northwick },
    std::pair { Param::ampFocus, AmpModel::loxley }, std::pair { Param::ampCascade, AmpModel::loxley }
};
constexpr auto index(AmpModel model) noexcept { return static_cast<std::size_t>(model); }
constexpr AmpModel ampModelFor(float value) noexcept
{
    for (auto model = ampModelNames.size() - 1; model > 0; --model)
        if (value >= static_cast<float>(model) - 0.5f)
            return static_cast<AmpModel>(model);
    return AmpModel::vesper;
}
} // namespace cyfrin
