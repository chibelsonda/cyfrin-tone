#pragma once

#include <cstddef>
#include <filesystem>
#include <vector>

namespace cyfrin
{
struct Wave
{
    unsigned rate = 48000;
    std::vector<float> left, right;
};

Wave readWave(const std::filesystem::path& path, std::size_t maximumFrames, std::size_t maximumBytes);
void writeWave(const std::filesystem::path& path, const Wave& audio);
std::vector<float> prepareImpulse(const Wave& source, double targetRate);
std::vector<float> prepareLimitedImpulse(const Wave& source, double targetRate, std::size_t frames, std::size_t limit);
Wave prepareStereoImpulse(const Wave& source, double targetRate, std::size_t maximumFrames);
} // namespace cyfrin
