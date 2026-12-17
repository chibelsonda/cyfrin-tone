#pragma once

#include "core/dsp/DelayLine.h"
#include "features/effects/modulation/StereoLfo.h"

namespace cyfrin
{
/**
 * @brief Chorus with two opposite moving taps in each input channel.
 *
 * Each channel has its own filtered delay history. One processing owner
 * advances the shared oscillator. Prepare before playback to allocate storage.
 */
class RedvaleChorus
{
public:
    /// Prepare the delay lines and rate-dependent return filters at @p sampleRate in Hz.
    void prepare(double sampleRate);

    /// Apply Rate in Hz, Delay and nominal Depth in ms, and additive Mix in percent.
    /// Wide scales the 0–3 ms depth control to 0–7.3 ms, keeping the early tap at least 1 ms behind the input.
    void configure(const Values& values, bool immediate) noexcept;

    /// Sum the two delayed voices with each channel's unity-gain dry signal.
    Stereo process(Stereo input) noexcept;

private:
    /// Owns one input channel's history and the filters that color its two taps.
    struct Channel
    {
        DelayLine line;
        OnePole shelf, firstLowPass, secondLowPass;
    };

    static constexpr float wideDepthMs = 7.3f;
    std::array<Channel, 2> channels;
    StereoLfo lfo;
    Smoother center, depth, mix;
    float samplesPerMillisecond = 48.0f;
    float shelfCoefficient = 0.0f, lowPassCoefficient = 0.0f;
};
} // namespace cyfrin
