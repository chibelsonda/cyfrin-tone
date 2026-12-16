#include "core/dsp/OversampledWaveshaper.h"

#include <numbers>

namespace cyfrin
{
template<unsigned Factor>
void OversampledWaveshaperAt<Factor>::prepare(double sampleRate, float dcCutoff) noexcept
{
    channels = {};
    dcCoefficient = lowpassCoefficient(dcCutoff, sampleRate * factor);
    constexpr auto pi = std::numbers::pi_v<float>;
    // Preserve the original cutoff of 0.428 times the input rate in every mode.
    constexpr auto cutoff = 0.428f / factor;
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

template class OversampledWaveshaperAt<2>;
template class OversampledWaveshaperAt<4>;
template class OversampledWaveshaperAt<8>;

void SelectableWaveshaper::prepare(double sampleRate, OversamplingMode mode, float dcCutoff) noexcept
{
    switch (mode)
    {
        case OversamplingMode::eco: active.emplace<OversampledWaveshaperAt<2>>().prepare(sampleRate, dcCutoff); break;
        case OversamplingMode::standard: active.emplace<OversampledWaveshaper>().prepare(sampleRate, dcCutoff); break;
        case OversamplingMode::high: active.emplace<OversampledWaveshaperAt<8>>().prepare(sampleRate, dcCutoff); break;
    }
}

void SelectableWaveshaper::reset() noexcept
{
    std::visit([](auto& waveshaper) { waveshaper.reset(); }, active);
}
} // namespace cyfrin
