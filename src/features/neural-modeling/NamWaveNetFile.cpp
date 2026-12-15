#if CYFRIN_ENABLE_NAM
#include "features/neural-modeling/NamWaveNetFile.h"
#include "features/neural-modeling/NamFileValidation.h"

#include <NAM/activations.h>
#include <nlohmann/json.hpp>

#include <cmath>
#include <stdexcept>

namespace cyfrin
{
namespace
{
using Json = nlohmann::json;
using nam_file::requireOptions;
constexpr int maximumChannels = 16;
constexpr int maximumKernel = 8;
// Bound prewarming, history storage, and per-frame work before Core allocates the network.
constexpr int maximumHistory = 16384;
constexpr std::size_t maximumWeights = 24576;

int boundedInteger(const Json& value, int maximum)
{
    if (!value.is_number_integer() || value < 1 || value > maximum)
        throw std::runtime_error("Unsupported NAM WaveNet dimensions");
    return value.get<int>();
}

int headChannels(const Json& layer, bool& bias)
{
    const auto head = layer.find("head");
    if (head != layer.end() && !head->is_null())
    {
        requireOptions(*head, { "out_channels", "kernel_size", "bias" });
        (void) boundedInteger(head->at("kernel_size"), 1);
        bias = head->at("bias").get<bool>();
        return boundedInteger(head->at("out_channels"), maximumChannels);
    }
    bias = layer.at("head_bias").get<bool>();
    return boundedInteger(layer.at("head_size"), maximumChannels);
}

bool isGated(const Json& layer)
{
    if (const auto mode = layer.find("gating_mode"); mode != layer.end())
    {
        if (*mode == "gated")
            return true;
        if (*mode == "none")
            return false;
        throw std::runtime_error("Unsupported NAM WaveNet gating mode");
    }
    return layer.value("gated", false);
}

void validateActivation(const Json& input)
{
    if (input.is_object())
        requireOptions(input, { "type" });
    else if (!input.is_string())
        throw std::runtime_error("NAM WaveNet requires a shared, unparameterized layer activation");
    const auto config = nam::activations::ActivationConfig::from_json(input);
    if (config.type == nam::activations::ActivationType::PReLU)
        throw std::runtime_error("NAM WaveNet PReLU parameters are unsupported");
}
} // namespace

std::size_t waveNetWeightCount(const nlohmann::json& config)
{
    requireOptions(config, { "condition_dsp", "head", "head_scale", "in_channels", "layers", "out_channels" });
    for (const auto* key : { "condition_dsp", "head" })
        if (config.contains(key) && !config.at(key).is_null())
            throw std::runtime_error("NAM WaveNet conditioning models and post-stack heads are unsupported");
    for (const auto* key : { "in_channels", "out_channels" })
        if (config.contains(key))
            (void) boundedInteger(config.at(key), 1);

    const auto scale = config.at("head_scale").get<double>();
    if (!std::isfinite(scale) || std::abs(scale) > 1000.0)
        throw std::runtime_error("NAM WaveNet head scale is outside the supported range");
    const auto& layers = config.at("layers");
    if (!layers.is_array() || layers.empty() || layers.size() > 4)
        throw std::runtime_error("NAM WaveNet requires one to four layer arrays");

    int previousChannels = 1, previousHead = 0, history = 0;
    std::size_t weights = 1; // NAM stores the final head scale after the convolution weights.
    for (const auto& layer : layers)
    {
        requireOptions(layer, { "activation", "bottleneck", "channels", "condition_size", "dilations", "gated",
                                "gating_mode", "groups_input", "groups_input_mixin", "head", "head_bias", "head_size",
                                "input_size", "kernel_size", "kernel_sizes" });
        const auto inputs = boundedInteger(layer.at("input_size"), maximumChannels);
        const auto channels = boundedInteger(layer.at("channels"), maximumChannels);
        (void) boundedInteger(layer.at("condition_size"), 1);
        for (const auto* key : { "groups_input", "groups_input_mixin" })
            if (layer.contains(key))
                (void) boundedInteger(layer.at(key), 1);
        if (inputs != previousChannels || (previousHead != 0 && channels != previousHead)
            || (layer.contains("bottleneck") && boundedInteger(layer.at("bottleneck"), maximumChannels) != channels))
            throw std::runtime_error("NAM WaveNet layer arrays have incompatible dimensions");
        validateActivation(layer.at("activation"));
        bool bias = false;
        const auto head = headChannels(layer, bias);
        const auto gatedChannels = isGated(layer) ? 2 * channels : channels;
        const auto& dilations = layer.at("dilations");
        if (!dilations.is_array() || dilations.empty() || dilations.size() > 16)
            throw std::runtime_error("NAM WaveNet requires one to sixteen convolutions per layer array");
        const auto kernels = layer.find("kernel_sizes");
        if (kernels != layer.end() && (layer.contains("kernel_size") || !kernels->is_array() || kernels->size() != dilations.size()))
            throw std::runtime_error("NAM WaveNet kernel sizes must match the dilation count");

        // Rechannel projection and head projection, then each dilated convolution,
        // conditioning projection, and biased residual projection.
        weights += static_cast<std::size_t>(inputs * channels + head * (channels + static_cast<int>(bias)));
        for (std::size_t i = 0; i < dilations.size(); ++i)
        {
            const auto kernel = boundedInteger(kernels == layer.end() ? layer.at("kernel_size") : (*kernels)[i], maximumKernel);
            history += boundedInteger(dilations[i], maximumHistory) * (kernel - 1);
            weights += static_cast<std::size_t>(gatedChannels * (channels * kernel + 2) + channels * (channels + 1));
        }
        previousChannels = channels;
        previousHead = head;
    }
    if (previousHead != 1 || history > maximumHistory || weights > maximumWeights)
        throw std::runtime_error("NAM WaveNet must be mono and within the supported processing limit");
    return weights;
}
} // namespace cyfrin
#endif
