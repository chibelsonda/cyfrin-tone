#pragma once

#include "features/analyzer/ToneHarmonics.h"

#include <array>
#include <cstddef>
#include <filesystem>

namespace cyfrin
{
struct Wave;

struct ToneReferenceProfile
{
    static constexpr unsigned maxDurationSeconds = 60;
    static constexpr std::array bandEdgesHz { 20, 80, 200, 600, 2000, 6000, 20000 };

    unsigned sampleRate = 0;
    bool stereo = false;
    std::size_t firstFrame = 0, frameCount = 0, fullScaleFrames = 0;
    double peakDbfs = 0, rmsDbfs = 0, crestDb = 0, dynamicSpreadDb = 0;
    double stereoCorrelation = 1, sideEnergyFraction = 0;
    double centroidHz = 0, strongestHz = 0;
    std::array<double, bandEdgesHz.size() - 1> bandEnergyFractions {};
    ToneHarmonics harmonics {};
};

Wave readToneReferenceWave(const std::filesystem::path& file);
ToneReferenceProfile analyzeToneReference(const Wave& audio);
ToneReferenceProfile analyzeToneReferenceRange(const Wave& audio, double startSeconds, double endSeconds);
} // namespace cyfrin
