#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

namespace cyfrin
{
enum class CabinetModel { foundry, bedrock, bramble, anvil, windrow, kindling, lark };

struct CabinetModelInfo
{
    CabinetModel model;
    const char* id;
    const char* name;
};

inline constexpr std::array cabinetModels {
    CabinetModelInfo { CabinetModel::foundry, "foundry-4x12", "Foundry 4×12" },
    CabinetModelInfo { CabinetModel::bedrock, "bedrock-8x10", "Bedrock 8×10" },
    CabinetModelInfo { CabinetModel::bramble, "bramble-1x12", "Bramble 1×12" },
    CabinetModelInfo { CabinetModel::anvil, "anvil-2x12", "Anvil 2×12" },
    CabinetModelInfo { CabinetModel::windrow, "windrow-2x10", "Windrow 2×10" },
    CabinetModelInfo { CabinetModel::kindling, "kindling-1x8", "Kindling 1×8" },
    CabinetModelInfo { CabinetModel::lark, "lark-1x10", "Lark 1×10" }
};

constexpr auto index(CabinetModel model) noexcept { return static_cast<std::size_t>(model); }

constexpr std::optional<CabinetModel> cabinetModelForId(std::string_view id) noexcept
{
    for (const auto& info : cabinetModels)
        if (id == info.id)
            return info.model;
    return std::nullopt;
}

std::vector<float> cabinetImpulse(double sampleRate, CabinetModel model = CabinetModel::foundry);
} // namespace cyfrin
