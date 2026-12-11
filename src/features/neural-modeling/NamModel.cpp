#include "features/neural-modeling/NamModel.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <vector>

#if CYFRIN_ENABLE_NAM
 #include <NAM/lstm.h>
 #include <nlohmann/json.hpp>
#endif

namespace cyfrin
{
struct NamModel::Inference
{
   #if CYFRIN_ENABLE_NAM
    std::array<std::unique_ptr<nam::lstm::LSTM>, 2> channels;
   #endif
};

NamModel::NamModel() noexcept = default;
NamModel::~NamModel() = default;
bool NamModel::available() noexcept { return CYFRIN_ENABLE_NAM != 0; }

std::unique_ptr<NamModel> NamModel::load(const std::filesystem::path& path, double playbackRate)
{
    auto result = std::make_unique<NamModel>();
    if (path.empty())
        return result;
   #if CYFRIN_ENABLE_NAM
    using Json = nlohmann::json;
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    const auto size = input.tellg();
    if (size <= 0 || size > 1024 * 1024)
        throw std::runtime_error("NAM file is unreadable or exceeds 1 MiB");
    std::string contents(static_cast<std::size_t>(size), '\0');
    input.seekg(0);
    if (!input.read(contents.data(), size))
        throw std::runtime_error("Could not read the NAM file");
    const auto document = Json::parse(contents, [](int depth, Json::parse_event_t, Json&)
    {
        if (depth > 16)
            throw std::runtime_error("NAM file exceeds the nesting limit");
        return true;
    });
    if (!document.is_object() || document.value("architecture", std::string {}) != "LSTM")
        throw std::runtime_error("Only mono LSTM NAM models are supported");
    const auto version = document.value("version", std::string {});
    if (version.size() != 5 || version[0] != '0' || version[1] != '.' || version[3] != '.'
        || version[2] < '3' || version[2] > '5' || version[4] < '0' || version[4] > '9'
        || (version[2] == '5' && version[4] > '4'))
        throw std::runtime_error("Unsupported NAM file version");
    const auto rate = document.value("sample_rate", 48000.0);
    if (!std::isfinite(rate) || rate < 22050 || rate > 192000 || std::abs(rate - playbackRate) > 0.5)
        throw std::runtime_error("Set the audio device or DAW to the capture sample rate (" + std::to_string(static_cast<unsigned>(std::lround(rate))) + " Hz)");
    const auto& config = document.at("config");
    const auto readDimension = [&config](const char* id, unsigned minimum, unsigned maximum, unsigned fallback)
    {
        if (!config.contains(id))
            return fallback;
        const auto& dimension = config.at(id);
        if (!dimension.is_number_integer() || dimension < minimum || dimension > maximum)
            throw std::runtime_error("Unsupported NAM LSTM dimensions");
        return dimension.get<unsigned>();
    };
    if (!config.is_object())
        throw std::runtime_error("Invalid NAM LSTM configuration");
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
    std::vector<float> weights;
    weights.reserve(weightCount);
    for (const auto& weight : encoded)
    {
        if (!weight.is_number())
            throw std::runtime_error("NAM weights must be numeric");
        const auto value = weight.get<float>();
        if (!std::isfinite(value) || std::abs(value) > 1000)
            throw std::runtime_error("NAM weights are outside the supported range");
        weights.push_back(value);
    }

    if (const auto entry = document.find("metadata"); entry != document.end() && entry->is_object())
    {
        if (const auto label = entry->find("name"); label != entry->end() && label->is_string())
            result->name = label->get<std::string>().substr(0, 100);
        if (const auto type = entry->find("gear_type"); type != entry->end() && type->is_string())
        {
            const auto value = type->get<std::string>();
            result->combined = value == "amp_cab" || value == "amp+cab" || value == "full_rig";
        }
    }
    result->model = std::make_unique<Inference>();
    for (auto& channel : result->model->channels)
    {
        channel = std::make_unique<nam::lstm::LSTM>(1, 1, static_cast<int>(layers), 1, static_cast<int>(hidden), weights, rate);
        channel->Reset(rate, 128);
    }
    return result;
   #else
    (void) playbackRate;
    throw std::runtime_error("This build has no Neural Amp Modeler backend");
   #endif
}

void NamModel::configure(const Values& values, double rate, bool immediate) noexcept
{
    inputGain.target = dbToGain(values[index(Param::namInput)]);
    outputGain.target = dbToGain(values[index(Param::namOutput)]);
    if (immediate)
    {
        inputGain.setImmediate(inputGain.target);
        outputGain.setImmediate(outputGain.target);
        inputGain.coefficient = outputGain.coefficient = timeCoefficient(12, rate);
        dcCoefficient = lowpassCoefficient(18, rate);
    }
}

Stereo NamModel::process(Stereo input) noexcept
{
   #if CYFRIN_ENABLE_NAM
   #if defined(EIGEN_RUNTIME_NO_MALLOC) && !defined(NDEBUG)
    const auto previousAllocationPolicy = Eigen::internal::is_malloc_allowed();
    Eigen::internal::set_is_malloc_allowed(false);
   #endif
    const auto inputTrim = inputGain.next();
    const auto outputTrim = outputGain.next();
    for (std::size_t channel = 0; channel < alignment.front().size(); ++channel)
    {
        auto source = input[channel] * inputTrim;
        float destination = 0;
        auto* sourcePointer = &source;
        auto* destinationPointer = &destination;
        model->channels[channel]->process(&sourcePointer, &destinationPointer, 1);
        const auto safe = std::isfinite(destination) ? std::clamp(destination, -8.0f, 8.0f) : 0.0f;
        input[channel] = outputTrim * (safe - dc[channel].process(safe, dcCoefficient));
    }
   #if defined(EIGEN_RUNTIME_NO_MALLOC) && !defined(NDEBUG)
    Eigen::internal::set_is_malloc_allowed(previousAllocationPolicy);
   #endif
   #endif
    const auto output = alignment[position];
    alignment[position] = input;
    if (++position == alignment.size())
        position = 0;
    return output;
}
} // namespace cyfrin
