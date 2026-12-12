#include "features/neural-modeling/NamFile.h"

#include <cmath>
#include <fstream>
#include <stdexcept>

#if CYFRIN_ENABLE_NAM
 #include <nlohmann/json.hpp>
#endif

namespace cyfrin
{
namespace
{
constexpr std::size_t maximumNamBytes = 1024 * 1024;

[[maybe_unused]] NamCategory categoryFor(std::string_view key) noexcept
{
    if (key == "amp") return NamCategory::amp;
    if (key == "amp_cab" || key == "amp+cab") return NamCategory::ampCab;
    if (key == "pedal") return NamCategory::pedal;
    if (key == "pedal_amp") return NamCategory::pedalAmp;
    if (key == "amp_pedal_cab" || key == "full_rig") return NamCategory::pedalAmpCab;
    if (key == "preamp") return NamCategory::preamp;
    if (key == "power_amp") return NamCategory::powerAmp;
    if (key == "studio") return NamCategory::studio;
    return NamCategory::unknown;
}
} // namespace

bool NamMetadata::matchesRate(double rate) const noexcept
{
    return std::isfinite(rate) && std::abs(sampleRate - rate) <= 0.5;
}

std::string NamFile::read(const std::filesystem::path& path)
{
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error))
        throw std::runtime_error("Choose a readable NAM file");
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    const auto size = input.tellg();
    if (size <= 0 || size > static_cast<std::streamoff>(maximumNamBytes))
        throw std::runtime_error("NAM file is unreadable or exceeds 1 MiB");
    std::string contents(static_cast<std::size_t>(size), '\0');
    input.seekg(0);
    if (!input.read(contents.data(), size))
        throw std::runtime_error("Could not read the NAM file");
    return contents;
}

NamFile NamFile::parse(std::string_view contents)
{
   #if CYFRIN_ENABLE_NAM
    using Json = nlohmann::json;
    if (contents.empty() || contents.size() > maximumNamBytes)
        throw std::runtime_error("NAM file is unreadable or exceeds 1 MiB");
    const auto document = Json::parse(contents, [](int depth, Json::parse_event_t, Json&)
    {
        if (depth > 16)
            throw std::runtime_error("NAM file exceeds the nesting limit");
        return true;
    }, false);
    if (document.is_discarded())
        throw std::runtime_error("Invalid NAM JSON");
    if (!document.is_object() || document.value("architecture", std::string {}) != "LSTM")
        throw std::runtime_error("Only mono LSTM NAM models are supported");
    const auto version = document.value("version", std::string {});
    if (version.size() != 5 || version[0] != '0' || version[1] != '.' || version[3] != '.'
        || version[2] < '3' || version[2] > '5' || version[4] < '0' || version[4] > '9'
        || (version[2] == '5' && version[4] > '4'))
        throw std::runtime_error("Unsupported NAM file version");
    const auto rate = document.value("sample_rate", 48000.0);
    if (!std::isfinite(rate) || rate < 22050 || rate > 192000)
        throw std::runtime_error("Unsupported NAM sample rate");

    const auto& config = document.at("config");
    if (!config.is_object())
        throw std::runtime_error("Invalid NAM LSTM configuration");
    const auto readDimension = [&config](const char* id, unsigned minimum, unsigned maximum, unsigned fallback)
    {
        const auto dimension = config.find(id);
        if (dimension == config.end())
            return fallback;
        if (!dimension->is_number_integer() || *dimension < minimum || *dimension > maximum)
            throw std::runtime_error("Unsupported NAM LSTM dimensions");
        return dimension->get<unsigned>();
    };
    const auto hidden = readDimension("hidden_size", 1, 16, 0);
    const auto layers = readDimension("num_layers", 1, 2, 0);
    if (hidden == 0 || layers == 0 || readDimension("input_size", 1, 1, 0) != 1
        || readDimension("in_channels", 1, 1, 1) != 1 || readDimension("out_channels", 1, 1, 1) != 1)
        throw std::runtime_error("Unsupported NAM LSTM dimensions");
    const auto weightCount = hidden * (4 * (1 + hidden) + 6)
                           + (layers - 1) * hidden * (8 * hidden + 6) + hidden + 1;
    const auto& encoded = document.at("weights");
    if (!encoded.is_array() || encoded.size() != weightCount)
        throw std::runtime_error("NAM weights do not match the declared architecture");
    NamFile result { {}, layers, hidden, {} };
    result.weights.reserve(weightCount);
    for (const auto& weight : encoded)
    {
        if (!weight.is_number())
            throw std::runtime_error("NAM weights must be numeric");
        const auto value = weight.get<float>();
        if (!std::isfinite(value) || std::abs(value) > 1000)
            throw std::runtime_error("NAM weights are outside the supported range");
        result.weights.push_back(value);
    }

    result.metadata.sampleRate = rate;
    if (const auto metadata = document.find("metadata"); metadata != document.end() && metadata->is_object())
    {
        const auto field = [&metadata](const char* key)
        {
            const auto value = metadata->find(key);
            if (value == metadata->end() || !value->is_string())
                return std::string {};
            const auto& text = value->get_ref<const std::string&>();
            if (text.size() <= 100)
                return text;
            std::size_t end = 100;
            while ((static_cast<unsigned char>(text[end]) & 0xc0u) == 0x80u)
                --end;
            return text.substr(0, end);
        };
        result.metadata.name = field("name");
        result.metadata.author = field("modeled_by");
        result.metadata.make = field("gear_make");
        result.metadata.model = field("gear_model");
        result.metadata.category = categoryFor(field("gear_type"));
        const auto reference = [&metadata](const char* key) -> std::optional<float>
        {
            const auto value = metadata->find(key);
            if (value == metadata->end() || !value->is_number())
                return std::nullopt;
            const auto dbu = value->get<double>();
            if (!std::isfinite(dbu) || dbu < NamCalibration::minimumDbu || dbu > NamCalibration::maximumDbu)
                return std::nullopt;
            return static_cast<float>(dbu);
        };
        result.metadata.calibration = { reference("input_level_dbu"), reference("output_level_dbu") };
    }
    return result;
   #else
    (void) contents;
    throw std::runtime_error("This build has no Neural Amp Modeler backend");
   #endif
}
} // namespace cyfrin
