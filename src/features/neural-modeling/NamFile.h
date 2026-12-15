#pragma once

#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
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
    bool matchesRate(double rate) const noexcept;
};

/// Validated NAM architecture metadata and model weights before runtime construction.
struct NamFile
{
    NamMetadata metadata;
    unsigned layers, hiddenSize;
    std::vector<float> weights;

    /// Read a bounded capture file from disk on the control side.
    static std::string read(const std::filesystem::path& path);
    /// Validate the capture schema and decode its recurrent weights before inference is constructed.
    static NamFile parse(std::string_view contents);
};
} // namespace cyfrin
