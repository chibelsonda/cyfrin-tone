#include "features/neural-modeling/NamFile.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <utility>

#if CYFRIN_ENABLE_NAM
 #include "features/neural-modeling/NamA2File.h"
 #include "features/neural-modeling/NamFileValidation.h"
 #include "features/neural-modeling/NamWaveNetFile.h"
 #include <nlohmann/json.hpp>
#endif

namespace cyfrin
{
#if CYFRIN_ENABLE_NAM
void nam_file::requireOptions(const nlohmann::json& object, std::initializer_list<std::string_view> allowed)
{
    if (!object.is_object())
        throw std::runtime_error("Invalid NAM architecture configuration");
    for (auto item = object.begin(); item != object.end(); ++item)
        if (std::ranges::find(allowed, item.key()) == allowed.end())
            throw std::runtime_error("Unsupported NAM architecture option: " + item.key());
}

std::vector<float> nam_file::readWeights(const nlohmann::json& encoded, std::size_t expectedCount)
{
    if (!encoded.is_array() || encoded.size() != expectedCount)
        throw std::runtime_error("NAM weights do not match the declared architecture");
    std::vector<float> weights;
    weights.reserve(expectedCount);
    for (const auto& weight : encoded)
    {
        if (!weight.is_number())
            throw std::runtime_error("NAM weights must be numeric");
        const auto value = weight.get<float>();
        if (!std::isfinite(value) || std::abs(value) > 1000)
            throw std::runtime_error("NAM weights are outside the supported range");
        weights.push_back(value);
    }
    return weights;
}
#endif

namespace
{
constexpr std::size_t maximumNamBytes = 1024 * 1024;

#if CYFRIN_ENABLE_NAM
/// Validate the dimensions of a bounded mono LSTM before calculating its weight count.
NamFile::Lstm readLstm(const nlohmann::json& config)
{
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
    return { layers, hidden };
}

/// Count four gate projections and biases per recurrent layer, followed by the mono readout.
std::size_t lstmWeightCount(NamFile::Lstm config) noexcept
{
    const auto hidden = config.hiddenSize;
    return hidden * (4 * (1 + hidden) + 6) + (config.layers - 1) * hidden * (8 * hidden + 6) + hidden + 1;
}

/// Validate the file version and topology together so newer formats reach only their supported backend.
NamFile readArchitecture(const nlohmann::json& document, double rate, NamA2Size size)
{
    const auto architecture = document.value("architecture", std::string {});
    const auto version = document.value("version", std::string {});
    NamFile result;
    if (architecture == "SlimmableContainer" || (architecture == "WaveNet" && (version == "0.6.0" || version == "0.7.0")))
    {
        auto a2 = nam_file::readA2Capture(document, rate, size);
        result.architecture = std::move(a2.architecture);
        result.weights = std::move(a2.weights);
        return result;
    }
    if (size == NamA2Size::nano)
        throw std::runtime_error("NAM capture has no A2 Nano model");
    if (architecture != "LSTM" && architecture != "WaveNet")
        throw std::runtime_error("Supported NAM architectures are mono LSTM, classic mono WaveNet, and A2");
    // Trainer 0.13 writes version 0.7.0. Its mono LSTM still uses the legacy recurrent layout.
    const auto currentLstm = architecture == "LSTM" && version == "0.7.0";
    const auto classic = version.size() == 5 && version[0] == '0' && version[1] == '.' && version[3] == '.'
        && version[2] >= '3' && version[2] <= '5' && version[4] >= '0' && version[4] <= '9'
        && (version[2] != '5' || version[4] <= '4');
    if (!classic && !currentLstm)
        throw std::runtime_error("Unsupported NAM file version");

    const auto& config = document.at("config");
    if (!config.is_object())
        throw std::runtime_error("Invalid NAM configuration");
    std::size_t weightCount;
    if (architecture == "LSTM")
    {
        if (currentLstm)
            nam_file::requireOptions(config, { "input_size", "hidden_size", "num_layers", "in_channels", "out_channels" });
        const auto lstm = readLstm(config);
        weightCount = lstmWeightCount(lstm);
        result.architecture = lstm;
    }
    else
    {
        weightCount = waveNetWeightCount(config);
        result.architecture = NamFile::WaveNet { config.dump() };
    }
    result.weights = nam_file::readWeights(document.at("weights"), weightCount);
    return result;
}
#endif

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

bool NamMetadata::supportsRate(double rate) noexcept
{
    return rate >= 22050.0 && rate <= 192000.0;
}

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

NamFile NamFile::parse(std::string_view contents, NamA2Size size)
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
    if (document.is_discarded() || !document.is_object())
        throw std::runtime_error("Invalid NAM JSON");
    const auto rate = document.value("sample_rate", 48000.0);
    if (!NamMetadata::supportsRate(rate))
        throw std::runtime_error("Unsupported NAM sample rate");

    auto result = readArchitecture(document, rate, size);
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
    (void) size;
    throw std::runtime_error("This build has no Neural Amp Modeler backend");
   #endif
}
} // namespace cyfrin
