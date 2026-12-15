#pragma once

#include "core/dsp/OversampledWaveshaper.h"
#include "features/neural-modeling/NamFile.h"

#include <array>
#include <filesystem>
#include <memory>
#include <string>

namespace cyfrin
{
/**
 * @brief Wraps a validated mono NAM capture with independent inference state per channel.
 *
 * Each instance owns both recurrent networks and their calibration trims.
 * After loading, one processing thread owns the inference and alignment state.
 */
class NamModel
{
public:
    NamModel() noexcept;
    ~NamModel();
    /**
     * @brief Load a mono LSTM capture and prepare independent inference state for both channels.
     * @param path Capture file, or an empty path for the circuit fallback.
     * @param playbackRate Engine sample rate in Hz, which must match the capture rate.
     * @return The model instance, with no inference state for an empty path.
     * @pre Call off the audio callback because loading allocates and reads files.
     */
    static std::unique_ptr<NamModel> load(const std::filesystem::path& path, double playbackRate);
    /// Return whether this build includes a neural inference backend.
    static bool available() noexcept;
    bool loaded() const noexcept { return model != nullptr; }
    bool includesCabinet() const noexcept { return metadata.includesCabinet(); }
    const std::string& displayName() const noexcept { return metadata.name; }
    NamCalibration calibration() const noexcept { return metadata.calibration; }
    /// Update calibrated input and output gain ramps at the supplied sample rate in Hz.
    void configure(const Values& values, double rate, bool immediate) noexcept;
    /// Advance stereo inference for one input frame and return the aligned output.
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
