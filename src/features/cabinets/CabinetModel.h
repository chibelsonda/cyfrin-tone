#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cyfrin
{
/// Stable factory cabinet model identifiers stored in the rig.
enum class CabinetModel { foundry, bedrock, bramble, anvil, windrow, kindling, lark, crossbeam, redvale };
/// Stable factory microphone and placement choices for cabinet voicing.
enum class CabinetMicrophone
{
    factory, coilD1, coilD1OnAxis, weftR1, folioC1, room41, coilD1At25cm, coilD1EdgeAt25cm,
    weftR1OnAxis, folioC1OnAxis, room41Centered
};

/// Identify one of the two microphone paths in a modeled cabinet.
enum class CabinetMic { first, second };

/// Fine offsets from the selected microphone position, in millimetres and horizontal degrees.
struct CabinetMicAdjustment
{
    int lateralMm = 0;
    int depthMm = 0;
    int angleDegrees = 0;

    bool operator==(const CabinetMicAdjustment&) const = default;
};

/// Primary and optional blend microphone settings used to prepare cabinet responses.
struct CabinetVoicing
{
    CabinetModel model = CabinetModel::foundry;
    CabinetMicrophone microphone = CabinetMicrophone::factory;
    std::optional<CabinetMicrophone> blendMicrophone = std::nullopt;
    CabinetMicAdjustment primaryAdjustment {}, secondaryAdjustment {};

    bool operator==(const CabinetVoicing&) const = default;
};

/// Stable microphone metadata shared by model selection and rendering.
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

/// Resolve a serialized microphone ID or return no match.
constexpr std::optional<CabinetMicrophone> cabinetMicrophoneForId(std::string_view id) noexcept
{
    for (const auto& info : cabinetMicrophones)
        if (id == info.id)
            return info.microphone;
    return std::nullopt;
}

/// Stable cabinet metadata shared by factory selection and preset compatibility.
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
    CabinetModelInfo { CabinetModel::crossbeam, "crossbeam-4x10", "Crossbeam 4×10" },
    CabinetModelInfo { CabinetModel::redvale, "redvale-4x12", "Redvale 4×12" }
};

constexpr auto index(CabinetModel model) noexcept { return static_cast<std::size_t>(model); }

/// Check whether the microphone is selectable for the specified factory cabinet.
constexpr bool supportsCabinetMicrophone(CabinetModel model, CabinetMicrophone microphone) noexcept
{
    return index(model) < cabinetModels.size() && index(microphone) < cabinetMicrophones.size();
}

/// Resolve a serialized cabinet model ID or return no match.
constexpr std::optional<CabinetModel> cabinetModelForId(std::string_view id) noexcept
{
    for (const auto& info : cabinetModels)
        if (id == info.id)
            return info.model;
    return std::nullopt;
}

/// Generate the requested factory cabinet response at the sample rate in Hz. Preparation allocates storage.
std::vector<float> cabinetImpulse(double sampleRate, CabinetModel model = CabinetModel::foundry,
                                  CabinetMicrophone microphone = CabinetMicrophone::factory,
                                  CabinetMicAdjustment adjustment = {});

/// Encode the three integer offsets for rig state and recorded asset changes.
std::string encodeCabinetMicAdjustment(CabinetMicAdjustment adjustment);
/// Parse bounded integer offsets for this microphone. Return no value for invalid text or geometry.
std::optional<CabinetMicAdjustment> decodeCabinetMicAdjustment(std::string_view text, CabinetModel model,
                                                              CabinetMicrophone microphone) noexcept;

/// Generate the Room 41 reflections without its direct arrival, at the given sample rate in Hz.
/// The response starts on the close cabinet timeline and allocates storage during preparation.
std::vector<float> cabinetRoomImpulse(double sampleRate, CabinetModel model);
} // namespace cyfrin
