#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <vector>

namespace cyfrin
{
struct Wave;

inline constexpr unsigned namV3SampleRate = 48000;
inline constexpr float namCaptureNearFullScale = 0.999f; ///< Absolute sample threshold for a possible clipped return.

/// Findings that require a different recording or manual review in the NAM trainer.
enum class NamCaptureIssue
{
    stereo, wrongRate, differentLengths, referenceMarkersMissing,
    silentResponse, nearFullScale, responseMarkersMissing, offsetsDisagree,
    repeatCheckUncertain, repeatTimingChanged
};

/// Offline checks for a standard NAM v3 excitation and its recorded hardware response.
struct NamCaptureCheck
{
    float responsePeak = 0.0f; ///< Absolute peak across recorded channels, as linear full scale.
    std::size_t nearFullScaleFrames = 0;
    std::optional<int> onsetOffset; ///< Signed samples at 48 kHz. A positive offset means the response is late.
    std::optional<int> repeatOffset; ///< Signed sample shift in the closing passage relative to the opening passage.
    std::vector<NamCaptureIssue> issues;
};

/**
 * @brief Check the WAV pair and estimate the response onset at both standard v3 sync positions.
 * @param excitation Decoded trainer input with finite samples, at its original level and timeline position.
 * @param response Decoded recording with finite samples, exported over the same timeline range.
 * @return Level and format findings, plus an onset offset when both markers agree.
 * @note The independent repeat comparison uses matched passages near the ends of the recording.
 */
NamCaptureCheck checkNamCapture(const Wave& excitation, const Wave& response);

/**
 * @brief Read two bounded WAVs and check the original samples without rewriting or resampling either file.
 * @throws std::runtime_error For an unreadable, invalid, oversized, or shared input and response file.
 * @note Run on a worker. File decoding allocates memory and can block on I/O.
 */
NamCaptureCheck checkNamCaptureFiles(const std::filesystem::path& excitation, const std::filesystem::path& response);

/**
 * @brief Decode a standard v3 training WAV for hardware playback.
 * @throws std::runtime_error If the file fails the bounded reader or the v3 format, marker or level checks.
 * @note Decodes and scans the full file. Use a worker before sending any samples to the device.
 */
Wave readNamTrainingWave(const std::filesystem::path& path);

/// Decode the bounded return WAV with the same limits as the offline capture checker.
Wave readNamResponseWave(const std::filesystem::path& path);
} // namespace cyfrin
