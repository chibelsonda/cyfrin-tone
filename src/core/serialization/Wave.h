#pragma once

#include <cstddef>
#include <filesystem>
#include <vector>

namespace cyfrin
{
/// Planar floating-point PCM with sample rate in Hz. An empty right channel represents mono.
struct Wave
{
    unsigned rate = 48000;
    std::vector<float> left, right;
};

/**
 * @brief Read bounded PCM from a WAV file.
 * @param path Source WAV path.
 * @param maximumFrames Maximum allowed sample frames.
 * @param maximumBytes Maximum allowed file bytes.
 * @throws std::runtime_error If the file or payload fails validation.
 */
Wave readWave(const std::filesystem::path& path, std::size_t maximumFrames, std::size_t maximumBytes);
/// Write PCM samples and a WAV header to the requested filesystem path.
void writeWave(const std::filesystem::path& path, const Wave& audio);
/// Convert an impulse to a normalized mono response at the target sample rate in Hz.
std::vector<float> prepareImpulse(const Wave& source, double targetRate);
/// Create a target-rate mono response with the requested frame size and impulse limit.
std::vector<float> prepareLimitedImpulse(const Wave& source, double targetRate, std::size_t frames, std::size_t limit);
/// Resample a supported impulse to the target rate while preserving stereo channels and limiting its length.
Wave prepareStereoImpulse(const Wave& source, double targetRate, std::size_t maximumFrames);
} // namespace cyfrin
