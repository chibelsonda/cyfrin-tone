#include "features/neural-modeling/NamModel.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

#if CYFRIN_ENABLE_NAM
 #include <NAM/lstm.h>
 #include <NAM/wavenet/a2_fast.h>
 #include <NAM/wavenet/model.h>
#endif

namespace cyfrin
{
struct NamModel::Inference
{
   #if CYFRIN_ENABLE_NAM
    std::array<std::unique_ptr<nam::DSP>, 2> channels;
   #endif
};

NamModel::NamModel() noexcept = default;
NamModel::~NamModel() = default;
bool NamModel::available() noexcept { return CYFRIN_ENABLE_NAM != 0; }

std::unique_ptr<NamModel> NamModel::load(const std::filesystem::path& path, double playbackRate, NamA2Size size)
{
    auto result = std::make_unique<NamModel>();
    if (path.empty())
        return result;
   #if CYFRIN_ENABLE_NAM
    auto file = NamFile::parse(NamFile::read(path), size);
    const auto rate = file.metadata.sampleRate;
    if (!NamMetadata::supportsRate(playbackRate))
        throw std::runtime_error("NAM playback requires an audio rate from 22.05 to 192 kHz");
    if (!file.metadata.matchesRate(playbackRate))
        result->conversion = std::make_unique<NamRateConverter>(playbackRate, rate);
    result->metadata = std::move(file.metadata);
    result->model = std::make_unique<Inference>();
    const auto* lstm = std::get_if<NamFile::Lstm>(&file.architecture);
    if (lstm != nullptr)
    {
        for (auto& channel : result->model->channels)
            channel = std::make_unique<nam::lstm::LSTM>(1, 1, static_cast<int>(lstm->layers), 1,
                                                       static_cast<int>(lstm->hiddenSize), file.weights, rate);
    }
    else if (const auto* a2 = std::get_if<NamFile::A2>(&file.architecture))
    {
        result->hasA2SizeChoice = a2->canSelectSize;
        const auto config = nam::wavenet::a2_fast::create_a2_fast_config(nlohmann::json::parse(a2->config), rate);
        for (auto& channel : result->model->channels)
            channel = config->create(file.weights, rate);
    }
    else
    {
        const auto config = nlohmann::json::parse(std::get<NamFile::WaveNet>(file.architecture).config);
        for (auto& channel : result->model->channels)
            channel = nam::wavenet::parse_config_json(config, rate).create(file.weights, rate);
    }
    // Size convolution buffers for the single frame the rack renders. Reset also prewarms model history here.
    for (auto& channel : result->model->channels)
        channel->Reset(rate, lstm != nullptr ? 128 : 1);
    return result;
   #else
    (void) playbackRate;
    (void) size;
    throw std::runtime_error("This build has no Neural Amp Modeler backend");
   #endif
}

void NamModel::configure(const Values& values, double rate, bool immediate) noexcept
{
    const auto& calibration = metadata.calibration;
    const auto inputOffset = values[index(Param::namCalibrateInput)] >= 0.5f
        ? calibration.inputOffset(values[index(Param::namInputReference)]) : 0.0f;
    const auto outputOffset = values[index(Param::namCalibrateOutput)] >= 0.5f
        ? calibration.outputOffset(values[index(Param::namOutputReference)]) : 0.0f;
    inputGain.target = dbToGain(values[index(Param::namInput)] + inputOffset);
    outputGain.target = dbToGain(values[index(Param::namOutput)] + outputOffset);
    if (immediate)
    {
        inputGain.setImmediate(inputGain.target);
        outputGain.setImmediate(outputGain.target);
        inputGain.coefficient = outputGain.coefficient = timeCoefficient(12, rate);
        dcCoefficient = lowpassCoefficient(18, rate);
    }
}

Stereo NamModel::infer(Stereo input) noexcept
{
   #if CYFRIN_ENABLE_NAM
   #if defined(EIGEN_RUNTIME_NO_MALLOC) && !defined(NDEBUG)
    const auto previousAllocationPolicy = Eigen::internal::is_malloc_allowed();
    Eigen::internal::set_is_malloc_allowed(false);
   #endif
    for (std::size_t channel = 0; channel < input.size(); ++channel)
    {
        auto source = input[channel];
        float destination = 0;
        auto* sourcePointer = &source;
        auto* destinationPointer = &destination;
        model->channels[channel]->process(&sourcePointer, &destinationPointer, 1);
        input[channel] = std::isfinite(destination) ? std::clamp(destination, -8.0f, 8.0f) : 0.0f;
    }
   #if defined(EIGEN_RUNTIME_NO_MALLOC) && !defined(NDEBUG)
    Eigen::internal::set_is_malloc_allowed(previousAllocationPolicy);
   #endif
   #endif
    return input;
}

Stereo NamModel::process(Stereo input) noexcept
{
    const auto inputTrim = inputGain.next();
    const auto outputTrim = outputGain.next();
    for (auto& sample : input)
        sample *= inputTrim;
    if (conversion != nullptr)
    {
        conversion->pushInput(input);
        while (auto captureInput = conversion->nextCaptureFrame())
            conversion->pushCaptureOutput(infer(*captureInput));
        input = conversion->output();
    }
    else
        input = infer(input);
    for (std::size_t channel = 0; channel < input.size(); ++channel)
        input[channel] = outputTrim * (input[channel] - dc[channel].process(input[channel], dcCoefficient));

    const auto output = alignment[position];
    alignment[position] = input;
    if (++position == alignment.size())
        position = 0;
    return output;
}
} // namespace cyfrin
