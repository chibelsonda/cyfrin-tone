#pragma once

#include "core/dsp/DspPrimitives.h"

#include <algorithm>
#include <type_traits>

namespace cyfrin
{
/**
 * @brief Switch a drive circuit between prepared 4× and 8× voices.
 *
 * The two ratios retain separate filter and nonlinear histories. A linear
 * 12 ms fade runs on the processing thread and can reverse from its current
 * position if automation changes again. A settled mode processes one voice.
 * @tparam Pedal Drive processor with fixed-size, trivially copyable state.
 * @tparam Quality Parameter whose stored choices are 0 for 4× and 1 for 8×.
 */
template<class Pedal, Param Quality>
class SelectableDrive
{
public:
    /// Prepare both ratios and save clean histories at the device rate in Hz, before playback.
    void prepare(double rate) noexcept
    {
        initial[0].prepare(rate, OversamplingMode::standard);
        initial[1].prepare(rate, OversamplingMode::high);
        voices = initial;
        highWeight = target = parameters[index(Quality)].initial;
        fadeStep = static_cast<float>(1.0 / std::max(1.0, rate * 0.012));
    }

    /// Read the slot snapshot, snapping on initial setup and fading during playback.
    void configure(const Values& values, bool immediate) noexcept
    {
        const auto selected = param(values, Quality) >= 0.5f ? 1u : 0u;
        const std::array audible { highWeight < 1.0f, highWeight > 0.0f };
        for (std::size_t i = 0; i < voices.size(); ++i)
        {
            if (i != selected && (immediate || !audible[i]))
                continue;
            const auto dormant = !audible[i] && target != static_cast<float>(i);
            // Restore prepared coefficients and clear stale filter history without running setup on the audio thread.
            if (dormant)
                voices[i] = initial[i];
            voices[i].configure(values, immediate || dormant);
        }
        target = static_cast<float>(selected);
        if (immediate)
            highWeight = target;
    }

    /// Process one stereo frame with the current fade weight and the original causal delay.
    Stereo process(Stereo input) noexcept
    {
        if (highWeight != target)
            highWeight += std::clamp(target - highWeight, -fadeStep, fadeStep);
        if (highWeight == 0.0f)
            return voices[0].process(input);
        if (highWeight == 1.0f)
            return voices[1].process(input);

        const auto standard = voices[0].process(input);
        const auto high = voices[1].process(input);
        return blend(standard, high, highWeight);
    }

private:
    static_assert(std::is_trivially_copyable_v<Pedal>);
    std::array<Pedal, 2> voices, initial;
    float highWeight = 0.0f, target = 0.0f, fadeStep = 0.0f;
};
} // namespace cyfrin
