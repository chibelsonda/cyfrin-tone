#include "features/neural-modeling/NamModel.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

#if CYFRIN_ENABLE_NAM
 #include <NAM/lstm.h>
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
    auto file = NamFile::parse(NamFile::read(path));
    const auto rate = file.metadata.sampleRate;
    if (!file.metadata.matchesRate(playbackRate))
        throw std::runtime_error("Set the audio device or DAW to the capture sample rate (" + std::to_string(static_cast<unsigned>(std::lround(rate))) + " Hz)");
    result->metadata = std::move(file.metadata);
    result->model = std::make_unique<Inference>();
    for (auto& channel : result->model->channels)
    {
        channel = std::make_unique<nam::lstm::LSTM>(1, 1, static_cast<int>(file.layers), 1,
                                                          static_cast<int>(file.hiddenSize), file.weights, rate);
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
