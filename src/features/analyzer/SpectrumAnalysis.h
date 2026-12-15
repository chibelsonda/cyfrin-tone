#pragma once

#include "features/analyzer/SignalCapture.h"

#include <optional>
#include <vector>

namespace cyfrin
{
/// Worker or UI-side spectrum transform for snapshots from the audio capture tap.
class SpectrumAnalysis
{
public:
    static constexpr float floorDb = -96.0f;
    static constexpr float minimumHz = 20.0f, maximumHz = 20000.0f;

    /// Spectral peak frequency in Hz and corresponding level in dB.
    struct Peak { float hertz, db; };

    SpectrumAnalysis();
    ~SpectrumAnalysis();
    /// Transform the captured frames into a current frequency-domain view.
    void analyze(const SignalCapture::Frame& frame);
    /// Discard the current spectrum and cached peak information.
    void clear() noexcept;
    /// Return the highest frequency available in the current spectrum in Hz.
    float highestFrequency() const noexcept;
    /// Read a dB level across the requested band in Hz.
    float bandLevel(float lowHz, float highHz) const noexcept;
    /// Return the current dominant bin when a spectrum is available.
    std::optional<Peak> peak() const noexcept;

private:
    struct Transform;
    std::unique_ptr<Transform> transform;
    std::vector<float> levels;
    float binWidth = 0.0f;
};
} // namespace cyfrin
