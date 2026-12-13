#pragma once

#include "features/analyzer/SignalCapture.h"

#include <optional>
#include <vector>

namespace cyfrin
{
class SpectrumAnalysis
{
public:
    static constexpr float floorDb = -96.0f;
    static constexpr float minimumHz = 20.0f, maximumHz = 20000.0f;

    struct Peak { float hertz, db; };

    SpectrumAnalysis();
    ~SpectrumAnalysis();
    void analyze(const SignalCapture::Frame& frame);
    void clear() noexcept;
    float highestFrequency() const noexcept;
    float bandLevel(float lowHz, float highHz) const noexcept;
    std::optional<Peak> peak() const noexcept;

private:
    struct Transform;
    std::unique_ptr<Transform> transform;
    std::vector<float> levels;
    float binWidth = 0.0f;
};
} // namespace cyfrin
