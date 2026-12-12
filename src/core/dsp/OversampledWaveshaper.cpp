#include "core/dsp/OversampledWaveshaper.h"

#include <numbers>

namespace cyfrin
{
void OversampledWaveshaper::prepare(double sampleRate, float dcCutoff) noexcept
{
    channels = {};
    dcCoefficient = lowpassCoefficient(dcCutoff, sampleRate * 4);
    constexpr auto pi = std::numbers::pi_v<float>;
    constexpr auto cutoff = 0.107f;
    float sum = 0;
    for (std::size_t i = 0; i < taps; ++i)
    {
        const auto x = static_cast<float>(i) - static_cast<float>(taps / 2);
        const auto phase = 2 * pi * static_cast<float>(i) / static_cast<float>(taps - 1);
        const auto window = 0.42f - 0.5f * std::cos(phase) + 0.08f * std::cos(2 * phase);
        kernel[i] = window * (x == 0 ? 2 * cutoff : std::sin(2 * pi * cutoff * x) / (pi * x));
        sum += kernel[i];
    }
    for (auto& coefficient : kernel)
        coefficient /= sum;
}
} // namespace cyfrin
