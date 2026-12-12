#pragma once

#include "core/dsp/OversampledWaveshaper.h"
#include "features/neural-modeling/NamFile.h"

#include <array>
#include <filesystem>
#include <memory>
#include <string>

namespace cyfrin
{
class NamModel
{
public:
    NamModel() noexcept;
    ~NamModel();
    static std::unique_ptr<NamModel> load(const std::filesystem::path& path, double playbackRate);
    static bool available() noexcept;
    bool loaded() const noexcept { return model != nullptr; }
    bool includesCabinet() const noexcept { return metadata.includesCabinet(); }
    const std::string& displayName() const noexcept { return metadata.name; }
    NamCalibration calibration() const noexcept { return metadata.calibration; }
    void configure(const Values& values, double rate, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    struct Inference;
    std::unique_ptr<Inference> model;
    NamMetadata metadata;
    Smoother inputGain, outputGain;
    std::array<Stereo, OversampledWaveshaper::latency> alignment {};
    std::size_t position = 0;
    std::array<OnePole, 2> dc;
    float dcCoefficient = 0;
};
} // namespace cyfrin
