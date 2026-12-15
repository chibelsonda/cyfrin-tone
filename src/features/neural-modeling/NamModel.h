#pragma once

#include "core/dsp/OversampledWaveshaper.h"
#include "features/neural-modeling/NamFile.h"
#include "features/neural-modeling/NamRateConverter.h"

#include <array>
#include <filesystem>
#include <memory>
#include <string>

namespace cyfrin
{
/**
 * @brief Wraps a validated mono NAM capture with independent inference state per channel.
 *
 * Each instance owns one inference state per channel, calibration trims, and
 * any rate-conversion history. One processing thread advances that state after loading.
 */
class NamModel
{
public:
    NamModel() noexcept;
    ~NamModel();
    /** Load and prepare a capture off the audio thread. May allocate and access files.
     *  @param path Capture file, or an empty path for the circuit fallback.
     *  @param playbackRate Engine sampling rate in Hz from 22.05 to 192 kHz.
     *  @param size A2 playback preference for the capture file.
     *  @return An empty model object when path is empty, otherwise a prepared capture.
     *  @throws std::exception If the file is unsupported, unreadable, or incompatible with the rate or build.
     */
    static std::unique_ptr<NamModel> load(const std::filesystem::path& path, double playbackRate,
                                          NamA2Size size = NamA2Size::standard);
    /// Return whether this build includes a neural inference backend.
    static bool available() noexcept;
    bool loaded() const noexcept { return model != nullptr; }
    /// Additional conversion delay in engine samples, excluding the fixed amp alignment delay.
    std::size_t conversionLatency() const noexcept { return conversion != nullptr ? conversion->latency() : 0; }
    bool includesCabinet() const noexcept { return metadata.includesCabinet(); }
    const std::string& displayName() const noexcept { return metadata.name; }
    NamCalibration calibration() const noexcept { return metadata.calibration; }
    bool canSelectA2Size() const noexcept { return hasA2SizeChoice; }
    /// Set capture level controls in engineering units and initialize or update the gain smoothing.
    void configure(const Values& values, double rate, bool immediate) noexcept;
    /// Advance stereo inference for one input frame, including sample rate conversion when the capture clock differs.
    Stereo process(Stereo input) noexcept;

private:
    /// Run one frame at the model's native capture rate using its per-channel inference state.
    Stereo infer(Stereo input) noexcept;

    struct Inference;
    std::unique_ptr<Inference> model;
    std::unique_ptr<NamRateConverter> conversion;
    NamMetadata metadata;
    bool hasA2SizeChoice = false;
    Smoother inputGain, outputGain;
    std::array<Stereo, OversampledWaveshaper::latency> alignment {};
    std::size_t position = 0;
    std::array<OnePole, 2> dc;
    float dcCoefficient = 0;
};
} // namespace cyfrin
