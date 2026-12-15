#if CYFRIN_ENABLE_NAM
#include "features/neural-modeling/NamA2File.h"
#include "features/neural-modeling/NamFileValidation.h"

#include <NAM/wavenet/a2_fast.h>
#include <nlohmann/json.hpp>

#include <cmath>
#include <numeric>
#include <stdexcept>
#include <utility>

namespace cyfrin::nam_file
{
namespace
{
using Json = nlohmann::json;
namespace a2 = nam::wavenet::a2_fast;

/// Check integer types and ranges before Core narrows JSON dimensions to int.
void checkIntegers(const Json& object, std::initializer_list<const char*> keys, int maximum)
{
    for (const auto* key : keys)
        if (const auto item = object.find(key); item != object.end()
            && (!item->is_number_integer() || *item < 1 || *item > maximum))
            throw std::runtime_error("Unsupported NAM A2 dimension");
}

/// A2 accepts the trainer's inactive layer options. Active extensions change the weight layout.
void checkInactiveLayerOptions(const Json& layer)
{
    for (const auto* key : { "conv_pre_film", "conv_post_film", "input_mixin_pre_film", "input_mixin_post_film",
                             "activation_pre_film", "activation_post_film", "layer1x1_post_film", "head1x1_post_film" })
    {
        const auto option = layer.find(key);
        if (option == layer.end() || option->is_null() || *option == false)
            continue;
        requireOptions(*option, { "active", "shift", "groups" });
        if (option->value("active", true))
            throw std::runtime_error("NAM A2 requires inactive FiLM options");
    }
    if (const auto head = layer.find("head1x1"); head != layer.end() && !head->is_null())
    {
        requireOptions(*head, { "active", "out_channels", "groups" });
        if (head->value("active", true))
            throw std::runtime_error("NAM A2 requires an inactive head1x1 projection");
    }
}

/// Check topology extensions and numeric bounds before asking Core to match its fixed A2 layout.
int readChannels(const Json& config)
{
    requireOptions(config, { "layers", "head", "head_scale", "in_channels", "out_channels", "condition_dsp" });
    checkIntegers(config, { "in_channels", "out_channels" }, 1);
    if ((config.contains("condition_dsp") && !config.at("condition_dsp").is_null())
        || (config.contains("head") && !config.at("head").is_null()))
        throw std::runtime_error("NAM A2 requires the standard mono signal path");
    const auto scale = config.at("head_scale").get<double>();
    if (!std::isfinite(scale) || std::abs(scale) > 1000.0)
        throw std::runtime_error("NAM A2 head scale is outside the supported range");

    const auto& layers = config.at("layers");
    if (!layers.is_array() || layers.size() != 1)
        throw std::runtime_error("NAM A2 requires a single layer array");
    const auto& layer = layers.front();
    requireOptions(layer, { "input_size", "condition_size", "head", "channels", "kernel_sizes", "dilations", "activation",
                            "bottleneck", "head1x1", "layer1x1", "groups_input", "groups_input_mixin", "conv_pre_film",
                            "conv_post_film", "input_mixin_pre_film", "input_mixin_post_film", "activation_pre_film",
                            "activation_post_film", "layer1x1_post_film", "head1x1_post_film", "gated", "gating_mode",
                            "secondary_activation", "slimmable" });
    checkIntegers(layer, { "input_size", "condition_size", "groups_input", "groups_input_mixin" }, 1);
    checkIntegers(layer, { "channels", "bottleneck" }, 8);
    if (layer.value("gated", false) || layer.at("dilations") != a2::kDilations || layer.at("kernel_sizes") != a2::kKernelSizes)
        throw std::runtime_error("Unsupported NAM A2 dilation, kernel, or gating configuration");

    const auto& head = layer.at("head");
    requireOptions(head, { "out_channels", "kernel_size", "bias" });
    checkIntegers(head, { "out_channels", "kernel_size" }, a2::kHeadKernelSize);
    const auto& residual = layer.at("layer1x1");
    requireOptions(residual, { "active", "groups" });
    checkIntegers(residual, { "groups" }, 1);
    checkInactiveLayerOptions(layer);

    const auto& activations = layer.at("activation");
    if (!activations.is_array() || activations.size() != a2::kNumLayers)
        throw std::runtime_error("NAM A2 requires one activation per convolution");
    for (const auto& activation : activations)
        requireOptions(activation, { "type", "negative_slope" });

    int channels = 0;
    if (!a2::is_a2_shape(config, &channels))
        throw std::runtime_error("NAM file does not match A2 Standard or A2 Nano");
    return channels;
}

/// Count rechannel, dilated layers, residual and conditioning projections, then the biased head and its scale.
std::size_t weightCount(int channels) noexcept
{
    const auto kernels = std::accumulate(a2::kKernelSizes.begin(), a2::kKernelSizes.end(), 0);
    return static_cast<std::size_t>(channels + channels * channels * kernels
        + a2::kNumLayers * (channels * channels + 3 * channels) + channels * a2::kHeadKernelSize + 2);
}

/// Decode a single A2 model only after checking its declared rate and exact topology.
A2Capture readModel(const Json& document, double rate)
{
    const auto version = document.value("version", std::string {});
    if (document.value("architecture", std::string {}) != "WaveNet" || (version != "0.7.0" && version != "0.6.0"))
        throw std::runtime_error("NAM A2 requires a compatible WaveNet model");
    if (document.value("sample_rate", rate) != rate)
        throw std::runtime_error("NAM A2 submodel sample rate differs from its container");
    const auto& config = document.at("config");
    const auto channels = readChannels(config);
    // Finish weight validation before building the selected model's serialized configuration.
    auto weights = readWeights(document.at("weights"), weightCount(channels));
    return { { config.dump(), channels }, std::move(weights) };
}
} // namespace

A2Capture readA2Capture(const nlohmann::json& document, double rate, NamA2Size size)
{
    if (document.value("architecture", std::string {}) != "SlimmableContainer")
    {
        auto capture = readModel(document, rate);
        if (size == NamA2Size::nano && capture.architecture.channels != 3)
            throw std::runtime_error("NAM capture has no A2 Nano model");
        return capture;
    }

    if (document.value("version", std::string {}) != "0.7.0")
        throw std::runtime_error("Unsupported NAM A2 container version");
    if (const auto weights = document.find("weights"); weights != document.end())
        (void) readWeights(*weights, 0);
    const auto& config = document.at("config");
    requireOptions(config, { "submodels" });
    const auto& models = config.at("submodels");
    if (!models.is_array() || models.empty() || models.size() > 2)
        throw std::runtime_error("A2 containers support one or two A2 submodels");

    A2Capture selected;
    int previousChannels = 0;
    double previousLimit = 0.0;
    for (const auto& entry : models)
    {
        requireOptions(entry, { "max_value", "model" });
        const auto limit = entry.at("max_value").get<double>();
        if (!std::isfinite(limit) || limit <= previousLimit || limit > 1.0)
            throw std::runtime_error("NAM A2 container levels must increase through 1.0");
        auto model = readModel(entry.at("model"), rate);
        if (model.architecture.channels <= previousChannels)
            throw std::runtime_error("NAM A2 container models must be ordered by increasing size");
        previousLimit = limit;
        previousChannels = model.architecture.channels;
        // Validate every model. Playback size is fixed for this instance rather than driven by the level bounds.
        if (size == NamA2Size::standard || previousChannels == 3)
            selected = std::move(model);
    }
    if (previousLimit != 1.0)
        throw std::runtime_error("NAM A2 container lacks a full-size model");
    if (selected.architecture.channels == 0)
        throw std::runtime_error("NAM capture has no A2 Nano model");
    selected.architecture.canSelectSize = models.size() == 2;
    return selected;
}
} // namespace cyfrin::nam_file
#endif
