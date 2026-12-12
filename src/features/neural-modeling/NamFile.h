#pragma once

#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cyfrin
{
enum class NamCategory { amp, ampCab, pedal, pedalAmp, pedalAmpCab, preamp, powerAmp, studio, unknown };

inline constexpr std::array namCategoryNames {
    "Amplifier", "Amp + cabinet", "Pedal", "Pedal + amp", "Pedal + amp + cabinet",
    "Preamp", "Power amp", "Studio", "Uncategorized"
};
static_assert(namCategoryNames.size() == static_cast<std::size_t>(NamCategory::unknown) + 1);

struct NamCalibration
{
    static constexpr float minimumDbu = -60.0f;
    static constexpr float maximumDbu = 60.0f;
    std::optional<float> inputDbu, outputDbu;

    float inputOffset(float referenceDbu) const noexcept { return referenceDbu - inputDbu.value_or(referenceDbu); }
    float outputOffset(float referenceDbu) const noexcept { return outputDbu.value_or(referenceDbu) - referenceDbu; }
    bool operator==(const NamCalibration&) const = default;
};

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

struct NamFile
{
    NamMetadata metadata;
    unsigned layers, hiddenSize;
    std::vector<float> weights;

    static std::string read(const std::filesystem::path& path);
    static NamFile parse(std::string_view contents);
};
} // namespace cyfrin
