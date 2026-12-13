#include "features/analyzer/SpectrumAnalysis.h"

#include <juce_dsp/juce_dsp.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>

namespace cyfrin
{
struct SpectrumAnalysis::Transform
{
    explicit Transform(int size)
        : fft(std::countr_zero(static_cast<unsigned>(size))), window(static_cast<std::size_t>(size)),
          scratch(static_cast<std::size_t>(2 * size))
    {
        const auto radiansPerSample = 2.0f * std::numbers::pi_v<float> / static_cast<float>(size);
        for (std::size_t i = 0; i < window.size(); ++i)
            window[i] = 0.5f - 0.5f * std::cos(radiansPerSample * static_cast<float>(i));
    }

    void calculate(const std::array<float, SignalCapture::maximumWindow>& samples)
    {
        for (std::size_t i = 0; i < window.size(); ++i)
        {
            const auto sample = std::isfinite(samples[i]) ? std::clamp(samples[i], -32.0f, 32.0f) : 0.0f;
            scratch[i] = sample * window[i];
        }
        fft.performFrequencyOnlyForwardTransform(scratch.data(), true);
    }

    juce::dsp::FFT fft;
    std::vector<float> window, scratch;
};

SpectrumAnalysis::SpectrumAnalysis() = default;
SpectrumAnalysis::~SpectrumAnalysis() = default;

void SpectrumAnalysis::analyze(const SignalCapture::Frame& frame)
{
    if (frame.size < 4 || frame.size > SignalCapture::maximumWindow || !std::has_single_bit(static_cast<unsigned>(frame.size))
        || !std::isfinite(frame.rate) || frame.rate < 8000.0f)
    {
        clear();
        return;
    }
    if (!transform || transform->fft.getSize() != frame.size)
        transform = std::make_unique<Transform>(frame.size);
    binWidth = frame.rate / static_cast<float>(frame.size);
    levels.resize(static_cast<std::size_t>(frame.size / 2 + 1));
    transform->calculate(frame.left);
    std::copy_n(transform->scratch.begin(), levels.size(), levels.begin());
    if (frame.stereo)
    {
        transform->calculate(frame.right);
        for (std::size_t bin = 0; bin < levels.size(); ++bin)
            levels[bin] = std::max(levels[bin], transform->scratch[bin]);
    }

    // A periodic Hann sums to N/2. A real sinusoid contributes half its amplitude to the positive bin.
    const auto gain = 4.0f / static_cast<float>(frame.size);
    for (std::size_t bin = 0; bin < levels.size(); ++bin)
    {
        const auto edge = bin == 0 || bin + 1 == levels.size();
        levels[bin] = juce::Decibels::gainToDecibels(levels[bin] * gain * (edge ? 0.5f : 1.0f), floorDb);
    }
}

void SpectrumAnalysis::clear() noexcept
{
    levels.clear();
    binWidth = 0.0f;
}

float SpectrumAnalysis::highestFrequency() const noexcept
{
    return levels.empty() ? 0.0f : binWidth * static_cast<float>(levels.size() - 1);
}

float SpectrumAnalysis::bandLevel(float lowHz, float highHz) const noexcept
{
    if (levels.empty() || lowHz > highestFrequency())
        return floorDb;
    const auto last = static_cast<float>(levels.size() - 1);
    const auto low = std::clamp(lowHz / binWidth, 0.0f, last);
    const auto high = std::clamp(highHz / binWidth, low, last);
    const auto centre = (low + high) * 0.5f;
    const auto i = static_cast<std::size_t>(centre);
    auto db = std::lerp(levels[i], levels[std::min(i + 1, levels.size() - 1)], centre - static_cast<float>(i));
    for (auto bin = static_cast<std::size_t>(std::ceil(low)); bin <= static_cast<std::size_t>(high); ++bin)
        db = std::max(db, levels[bin]);
    return db;
}

std::optional<SpectrumAnalysis::Peak> SpectrumAnalysis::peak() const noexcept
{
    if (levels.empty())
        return {};
    const auto first = static_cast<std::size_t>(std::ceil(minimumHz / binWidth));
    const auto last = std::min(levels.size() - 1, static_cast<std::size_t>(maximumHz / binWidth));
    const auto start = levels.begin() + static_cast<std::ptrdiff_t>(first);
    const auto end = levels.begin() + static_cast<std::ptrdiff_t>(last + 1);
    const auto peak = std::max_element(start, end);
    if (*peak <= floorDb + 1.0f)
        return {};
    const auto before = *(peak - 1), after = peak + 1 < levels.end() ? *(peak + 1) : *peak;
    const auto curvature = before + after - 2.0f * *peak;
    const auto offset = curvature < 0.0f ? std::clamp(0.5f * (before - after) / curvature, -0.5f, 0.5f) : 0.0f;
    const auto hertz = (static_cast<float>(peak - levels.begin()) + offset) * binWidth;
    return Peak { std::clamp(hertz, minimumHz, std::min(maximumHz, highestFrequency())),
                  *peak - 0.25f * (before - after) * offset };
}
} // namespace cyfrin
