#pragma once

#include "core/serialization/Wave.h"

#include <cstddef>
#include <filesystem>
#include <functional>
#include <optional>

namespace cyfrin
{
/// Sample-aligned playback result over the held-out end passage of a standard v3 training pair.
struct NamTrainingEvaluation
{
    double errorToSignalRatio = 0.0; ///< Squared sample error divided by reference signal energy. Zero is an exact match.
    std::size_t comparedFrames = 0;
    Wave recorded, modeled; ///< The exact scored mono samples before audition-level matching.
};

/**
 * @brief Run a trained or saved capture through Cyfrin's native NAM playback with neutral trims.
 * @param capture Path to a compatible model. Runtime conversion aligns it to the WAVs' 48 kHz clock.
 * @param source Original v3 training signal at 48 kHz.
 * @param response Hardware return at 48 kHz and the same length as source.
 * @param delay Signed response offset at 48 kHz, within ±6,000 samples. Positive means the response arrives late.
 * @param canceled Optional worker-side cancellation check, polled between inference batches.
 * @return The linear error-to-signal energy ratio and aligned audition samples, or an empty result if canceled.
 * @throws std::exception If the model or validation passage cannot be evaluated.
 * @note Performs file I/O and inference offline. No rig or real-time inference state is shared.
 */
std::optional<NamTrainingEvaluation> evaluateNamTraining(const std::filesystem::path& capture, const Wave& source,
                                                        const Wave& response, int delay, const std::function<bool()>& canceled);
} // namespace cyfrin
