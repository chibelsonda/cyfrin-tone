#pragma once

#include "core/dsp/DspPrimitives.h"

#include <cmath>

namespace cyfrin
{
/**
 * @brief Runs a nonlinear shape at four times the input sampling rate.
 *
 * Linearly place intermediate samples between input frames, apply the shape
 * and DC blocker, then low-pass with a Blackman-windowed FIR before returning
 * one frame. Its 24 oversampled samples of group delay equal six input frames.
 */
class OversampledWaveshaper
{
public:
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
     * @brief Apply the nonlinear shape at four times the input rate and return one decimated stereo frame.
     * @param samples Current input frame in linear amplitude.
     * @param outputLevel Linear output gain after decimation.
     * @param shape Audio-thread callback taking a channel index and an oversampled scalar.
     */
    Stereo process(Stereo samples, float outputLevel, Shape shape) noexcept
    {
        for (std::size_t channel = 0; channel < channels.size(); ++channel)
        {
            auto& state = channels[channel];
            for (int step = 1; step <= 4; ++step)
            {
                const auto input = std::lerp(state.previous, samples[channel], static_cast<float>(step) * 0.25f);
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
    static constexpr std::size_t taps = 49;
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
} // namespace cyfrin
