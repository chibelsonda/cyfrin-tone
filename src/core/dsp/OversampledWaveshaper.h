#pragma once

#include "core/dsp/DspPrimitives.h"

#include <cmath>
#include <variant>

namespace cyfrin
{
/**
 * @brief Runs a nonlinear shape at a fixed multiple of the input sampling rate.
 *
 * Linearly place intermediate samples between input frames, apply the shape
 * and DC blocker, then low-pass with a Blackman-windowed FIR before returning
 * one frame. The decimator has six input frames of group delay at every factor.
 * @tparam Factor Number of shaping samples per input frame, either 2, 4, or 8.
 */
template<unsigned Factor>
class OversampledWaveshaperAt
{
public:
    static_assert(Factor == 2 || Factor == 4 || Factor == 8);
    static constexpr unsigned factor = Factor;
    static constexpr std::size_t latency = 6;
    /**
     * @brief Build the decimation kernel and initialize the DC blocker.
     * @param sampleRate Input sample rate in Hz.
     * @param dcCutoff DC blocker cutoff in Hz.
     * @pre Exclude processing during setup.
     */
    void prepare(double sampleRate, float dcCutoff = 22.0f) noexcept;
    /// Clear interpolator, filter, and decimation history while retaining the prepared kernel.
    void reset() noexcept { channels = {}; }

    template<typename Shape>
    /**
     * @brief Apply the nonlinear shape at the configured multiple and return one decimated stereo frame.
     * @param samples Current input frame in linear amplitude.
     * @param outputLevel Linear output gain after decimation.
     * @param shape Audio-thread callback taking a channel index and an oversampled scalar.
     */
    Stereo process(Stereo samples, float outputLevel, Shape shape) noexcept
    {
        for (std::size_t channel = 0; channel < channels.size(); ++channel)
        {
            auto& state = channels[channel];
            for (unsigned step = 1; step <= factor; ++step)
            {
                const auto input = std::lerp(state.previous, samples[channel], static_cast<float>(step) / factor);
                const auto shaped = shape(channel, input);
                state.history[state.cursor] = shaped - state.dc.process(shaped, dcCoefficient);
                if (++state.cursor == taps)
                    state.cursor = 0;
            }

            state.previous = samples[channel];
            float filtered = 0;
            auto cursor = state.cursor;
            for (const auto coefficient : kernel)
            {
                cursor = cursor == 0 ? taps - 1 : cursor - 1;
                filtered += coefficient * state.history[cursor];
            }
            samples[channel] = outputLevel * filtered;
        }
        return samples;
    }

private:
    static constexpr std::size_t taps = 2 * latency * factor + 1;
    struct Channel
    {
        std::array<float, taps> history {};
        std::size_t cursor = 0;
        OnePole dc;
        float previous = 0;
    };
    std::array<float, taps> kernel {};
    std::array<Channel, 2> channels {};
    float dcCoefficient = 0;
};

using OversampledWaveshaper = OversampledWaveshaperAt<4>;

/// Holds one prepared ratio in place. A playback owner changes modes by selecting among prepared voices.
class SelectableWaveshaper
{
public:
    /**
     * @brief Select and prepare one decimator and DC blocker in fixed storage.
     * @param sampleRate Base processing rate in Hz.
     * @param mode Oversampling mode to prepare for this voice.
     * @param dcCutoff DC blocker cutoff in Hz.
     * @pre Exclude processing of this voice during preparation.
     */
    void prepare(double sampleRate, OversamplingMode mode, float dcCutoff = 22.0f) noexcept;
    /// Clear histories while preserving the prepared filter and ratio.
    void reset() noexcept;

    template<class Shape>
    /// Process and decimate one stereo frame at the prepared ratio with a linear output gain.
    Stereo process(Stereo input, float outputLevel, Shape shape) noexcept
    {
        return std::visit([&](auto& waveshaper) { return waveshaper.process(input, outputLevel, shape); }, active);
    }

private:
    std::variant<OversampledWaveshaperAt<2>, OversampledWaveshaper, OversampledWaveshaperAt<8>> active {
        std::in_place_type<OversampledWaveshaper>
    };
};
} // namespace cyfrin
