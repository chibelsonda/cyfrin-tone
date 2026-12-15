#pragma once

#include "features/analyzer/ToneComparison.h"
#include "features/neural-modeling/NamCaptureCheck.h"
#include "features/neural-modeling/NamTrainingEvaluation.h"

#include <juce_core/juce_core.h>

#include <stop_token>

namespace cyfrin
{
inline constexpr int maximumNamTrainingEpochs = 100;

/// User-selected trainer environment and WAV pair. The trainer only sees temporary PCM copies.
struct NamTrainingRequest
{
    juce::File python, excitation, response;
    int epochs = 20;
};

/// Worker-side states for the progress display. Epoch zero means the trainer has not announced an epoch.
struct NamTrainingProgress
{
    enum class Stage { checking, starting, training, evaluating };
    Stage stage = Stage::checking;
    int epoch = 0;
    int epochPercent = 0;
};

/// Exportable bytes after native loading and holdout evaluation, with the input pair's diagnostics.
struct NamTrainingResult
{
    std::string model;
    NamCaptureCheck capture;
    NamTrainingEvaluation evaluation;
};

/**
 * @brief Run NAM training against a checked WAV pair and evaluate the exported result.
 * @param request Input files, interpreter and requested epoch count.
 * @param canceled Worker-safe cancellation query, polled during process supervision and inference.
 * @param progress Optional worker-side progress callback. Post UI updates to the message thread.
 * @return A validated model and diagnostics, or an empty result if canceled.
 * @throws std::runtime_error If the WAV pair, trainer process or resulting model cannot be used.
 * @note This is a blocking worker operation. Cancellation stops the child before the run's scratch directory is removed.
 */
std::optional<NamTrainingResult> runNamTraining(const NamTrainingRequest& request,
                                                const std::function<bool()>& canceled,
                                                const std::function<void(NamTrainingProgress)>& progress = {});

/// Publish the evaluated model to the chosen destination, leaving the existing file intact on write failure.
juce::Result exportNamTraining(const NamTrainingResult& result, const juce::File& destination);

/**
 * @brief Prepare loudness-matched monitor copies of the scored passage on a worker.
 * @param evaluation Sample-aligned hardware and model PCM from native evaluation.
 * @param rate Monitor playback rate in Hz.
 * @param stop Cancellation token for resampling the two clips.
 */
ToneComparison prepareNamTrainingComparison(const NamTrainingEvaluation& evaluation, unsigned rate, std::stop_token stop);
} // namespace cyfrin
