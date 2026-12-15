#include "features/neural-modeling/NamTrainingEvaluation.h"

#include "features/neural-modeling/NamCaptureCheck.h"
#include "features/neural-modeling/NamModel.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace cyfrin
{
std::optional<NamTrainingEvaluation> evaluateNamTraining(const std::filesystem::path& capture, const Wave& source,
                                                        const Wave& response, int delay, const std::function<bool()>& canceled)
{
    constexpr std::size_t holdoutFrames = 9 * namV3SampleRate;
    constexpr std::size_t warmupFrames = 4096; // Let the runtime's DC filter and model settle before scoring.
    constexpr int maximumDelay = static_cast<int>(namV3SampleRate / 8);
    constexpr auto playbackLatency = OversampledWaveshaper::latency;
    if (source.rate != namV3SampleRate || response.rate != source.rate || source.left.size() < holdoutFrames
        || response.left.size() != source.left.size() || !source.right.empty() || !response.right.empty()
        || delay < -maximumDelay || delay > maximumDelay)
        throw std::runtime_error("Invalid NAM validation passage or alignment.");
    if (canceled && canceled())
        return std::nullopt;

    const auto parsed = NamFile::parse(NamFile::read(capture));
    if (!parsed.metadata.matchesRate(namV3SampleRate))
        throw std::runtime_error("The trainer exported a model at an unexpected sample rate.");
    auto model = NamModel::load(capture, namV3SampleRate);
    model->configure(Values {}, namV3SampleRate, true);

    // Crop then delay exactly as the trainer does, keeping both samples inside the last nine seconds.
    const auto begin = source.left.size() - holdoutFrames + static_cast<std::size_t>(std::max(-delay, 0));
    const auto end = source.left.size() - static_cast<std::size_t>(std::max(delay, 0));
    NamTrainingEvaluation evaluation;
    const auto scoredFrames = end - begin - warmupFrames;
    evaluation.recorded.rate = evaluation.modeled.rate = namV3SampleRate;
    evaluation.recorded.left.reserve(scoredFrames);
    evaluation.modeled.left.reserve(scoredFrames);
    double error = 0.0, signal = 0.0;
    for (std::size_t i = begin; i < end + playbackLatency; ++i)
    {
        if ((i - begin) % 1024 == 0 && canceled && canceled())
            return std::nullopt;
        const auto sample = i < end ? source.left[i] : 0.0f;
        const auto modeled = model->process({ sample, sample })[0];
        if (i < begin + warmupFrames + playbackLatency)
            continue;
        const auto frame = i - playbackLatency;
        const auto aligned = delay >= 0 ? frame + static_cast<std::size_t>(delay) : frame - static_cast<std::size_t>(-delay);
        const auto recorded = response.left[aligned];
        const auto reference = static_cast<double>(recorded);
        const auto difference = static_cast<double>(modeled) - reference;
        signal += reference * reference;
        error += difference * difference;
        evaluation.recorded.left.push_back(recorded);
        evaluation.modeled.left.push_back(modeled);
    }
    if (signal <= 1.0e-12 || !std::isfinite(signal) || !std::isfinite(error))
        throw std::runtime_error("The exported model could not be scored against the validation return.");
    evaluation.comparedFrames = scoredFrames;
    evaluation.errorToSignalRatio = error / signal;
    return evaluation;
}
} // namespace cyfrin
