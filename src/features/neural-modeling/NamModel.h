#pragma once

#include "core/dsp/OversampledWaveshaper.h"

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
    bool includesCabinet() const noexcept { return combined; }
    const std::string& displayName() const noexcept { return name; }
    void configure(const Values& values, double rate, bool immediate) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    struct Inference;
    std::unique_ptr<Inference> model;
    std::string name;
    bool combined = false;
    Smoother inputGain, outputGain;
    std::array<Stereo, OversampledWaveshaper::latency> alignment {};
    std::size_t position = 0;
    std::array<OnePole, 2> dc;
    float dcCoefficient = 0;
};
} // namespace cyfrin
