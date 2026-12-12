#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

namespace cyfrin
{
enum class CabinetModel { foundry, bedrock, bramble, anvil, windrow, kindling, lark, crossbeam };
enum class CabinetMicrophone
{
    factory, coilD1, coilD1OnAxis, weftR1, folioC1, room41, coilD1At25cm, coilD1EdgeAt25cm,
    weftR1OnAxis, folioC1OnAxis, room41Centered
};

struct CabinetVoicing
{
    CabinetModel model = CabinetModel::foundry;
    CabinetMicrophone microphone = CabinetMicrophone::factory;
    std::optional<CabinetMicrophone> blendMicrophone = std::nullopt;

    bool operator==(const CabinetVoicing&) const = default;
};

struct CabinetMicrophoneInfo
{
    CabinetMicrophone microphone;
    const char* id;
    const char* name;
};

inline constexpr std::array cabinetMicrophones {
    CabinetMicrophoneInfo { CabinetMicrophone::factory, "factory", "Factory mic" },
    CabinetMicrophoneInfo { CabinetMicrophone::coilD1, "coil-d1", "Coil D1 angled" },
    CabinetMicrophoneInfo { CabinetMicrophone::coilD1OnAxis, "coil-d1-on-axis", "Coil D1 on-axis" },
    CabinetMicrophoneInfo { CabinetMicrophone::weftR1, "weft-r1", "Weft R1 ribbon" },
    CabinetMicrophoneInfo { CabinetMicrophone::folioC1, "folio-c1", "Folio C1 condenser" },
    CabinetMicrophoneInfo { CabinetMicrophone::room41, "room-41", "Room 41 omni" },
    CabinetMicrophoneInfo { CabinetMicrophone::coilD1At25cm, "coil-d1-25cm", "Coil D1 25 cm" },
    CabinetMicrophoneInfo { CabinetMicrophone::coilD1EdgeAt25cm, "coil-d1-25cm-edge", "Coil D1 25 cm edge" },
    CabinetMicrophoneInfo { CabinetMicrophone::weftR1OnAxis, "weft-r1-on-axis", "Weft R1 on-axis" },
    CabinetMicrophoneInfo { CabinetMicrophone::folioC1OnAxis, "folio-c1-on-axis", "Folio C1 on-axis" },
    CabinetMicrophoneInfo { CabinetMicrophone::room41Centered, "room-41-centered", "Room 41 centered" }
};

constexpr auto index(CabinetMicrophone microphone) noexcept { return static_cast<std::size_t>(microphone); }

constexpr bool originalCabinetMicrophone(CabinetMicrophone mic) noexcept
{
    return index(mic) <= index(CabinetMicrophone::coilD1EdgeAt25cm);
}

constexpr std::optional<CabinetMicrophone> cabinetMicrophoneForId(std::string_view id) noexcept
{
    for (const auto& info : cabinetMicrophones)
        if (id == info.id)
            return info.microphone;
    return std::nullopt;
}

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
    CabinetModelInfo { CabinetModel::lark, "lark-1x10", "Lark 1×10" },
    CabinetModelInfo { CabinetModel::crossbeam, "crossbeam-4x10", "Crossbeam 4×10" }
};

constexpr auto index(CabinetModel model) noexcept { return static_cast<std::size_t>(model); }

constexpr bool supportsCabinetMicrophone(CabinetModel model, CabinetMicrophone microphone) noexcept
{
    return index(model) < cabinetModels.size() && index(microphone) < cabinetMicrophones.size();
}

constexpr std::optional<CabinetModel> cabinetModelForId(std::string_view id) noexcept
{
    for (const auto& info : cabinetModels)
        if (id == info.id)
            return info.model;
    return std::nullopt;
}

std::vector<float> cabinetImpulse(double sampleRate, CabinetModel model = CabinetModel::foundry,
                                  CabinetMicrophone microphone = CabinetMicrophone::factory);
} // namespace cyfrin
