#pragma once

#include "features/neural-modeling/NamA2Size.h"

#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace cyfrin
{
/// Recognized NAM capture categories, including combinations that already contain a cabinet response.
enum class NamCategory { amp, ampCab, pedal, pedalAmp, pedalAmpCab, preamp, powerAmp, studio, unknown };

inline constexpr std::array namCategoryNames {
    "Amplifier", "Amp + cabinet", "Pedal", "Pedal + amp", "Pedal + amp + cabinet",
    "Preamp", "Power amp", "Studio", "Uncategorized"
};
static_assert(namCategoryNames.size() == static_cast<std::size_t>(NamCategory::unknown) + 1);

/// Optional input and output capture reference levels in dBu.
struct NamCalibration
{
    static constexpr float minimumDbu = -60.0f;
    static constexpr float maximumDbu = 60.0f;
    std::optional<float> inputDbu, outputDbu;

    float inputOffset(float referenceDbu) const noexcept { return referenceDbu - inputDbu.value_or(referenceDbu); }
    float outputOffset(float referenceDbu) const noexcept { return outputDbu.value_or(referenceDbu) - referenceDbu; }
    bool operator==(const NamCalibration&) const = default;
};

/// Capture identity, training sample rate in Hz, category, and optional calibration.
struct NamMetadata
{
    std::string name, author, make, model;
    double sampleRate = 48000.0;
    NamCategory category = NamCategory::unknown;
    NamCalibration calibration;

    const char* categoryName() const noexcept { return namCategoryNames[static_cast<std::size_t>(category)]; }
    bool includesCabinet() const noexcept { return category == NamCategory::ampCab || category == NamCategory::pedalAmpCab; }
    static bool supportsRate(double rate) noexcept;
    bool matchesRate(double rate) const noexcept;
};

/// Validated NAM architecture metadata and model weights before runtime construction.
struct NamFile
{
    /// Layer count and hidden width for a supported recurrent capture.
    struct Lstm { unsigned layers = 0, hiddenSize = 0; };
    /// Validated serialized WaveNet architecture configuration.
    struct WaveNet { std::string config; };
    /// Validated fixed A2 topology. Three channels identify Nano and eight identify Standard.
    struct A2 { std::string config; int channels = 0; bool canSelectSize = false; };

    NamMetadata metadata;
    std::variant<Lstm, WaveNet, A2> architecture { Lstm {} };
    std::vector<float> weights;

    /// Read a bounded capture file from disk on the control side.
    static std::string read(const std::filesystem::path& path);
    /** Validate the document and decode the requested model's weights before constructing inference state.
     *  @param contents Serialized NAM document.
     *  @param size A2 preference. The default uses the full-size model in the file.
     *  @throws std::exception If the capture is invalid or the requested variant is unavailable.
     */
    static NamFile parse(std::string_view contents, NamA2Size size = NamA2Size::standard);
    /**
     * @brief Tag an evaluated export with a NAM gear type, preserving the rest of the document.
     * @param contents Previously validated NAM model bytes.
     * @param category Standard NAM gear type. Unknown keeps the original bytes.
     * @throws std::exception If the type cannot be written or the document is invalid or too large.
     * @note Use on a worker. Parsing and serializing the document allocate memory.
     */
    static std::string withCategory(std::string_view contents, NamCategory category);
};
} // namespace cyfrin
