#pragma once

#include "core/dsp/OversampledWaveshaper.h"

#include <tuple>

namespace cyfrin
{
/**
 * @brief Asymmetric distortion with partial bass bypass and three oversampling modes.
 *
 * Prepare before processing. One processing owner advances the instance state.
 * Mode changes crossfade between latency-aligned processors with independent histories.
 */
class EmberDistortion
{
public:
    /**
     * @brief Initialize rate-dependent state before the first processing call.
     * @param sampleRate Processing sample rate in Hz.
     * @pre Stop processing this instance before preparing it.
     */
    void prepare(double sampleRate) noexcept;
    /**
     * @brief Update drive, tone, output level, and the oversampling mode.
     * @param values Rack parameter snapshot in the units and ranges defined by @c parameters.
     * @param immediate Snap smoothed controls when true. Otherwise use the configured transitions.
     */
    void configure(const Values& values, bool immediate) noexcept;
    /**
     * @brief Clip the upper portion of the signal asymmetrically and blend back part of the bass.
     * @param samples One stereo frame in linear amplitude.
     * @return The processed stereo frame.
     */
    Stereo process(Stereo samples) noexcept;

private:
    /// Rate-dependent state for a single oversampling ratio, advanced only while contributing to the mix.
    template<unsigned Factor>
    struct Voice
    {
        /// Prepare the FIR, DC blocker, bass split, and tone smoother from the input rate in Hz.
        void prepare(double rate) noexcept;
        /// Clear a dormant voice before it joins the crossfade, keeping the prepared coefficients.
        void reset() noexcept;
        /// Set the post-clip tone cutoff in Hz, snapping when a voice starts from silence.
        void configureTone(double rate, float cutoff, bool immediate) noexcept;
        /// Apply the asymmetric clipping and bass feed at this ratio using linear drive and output gains.
        Stereo process(Stereo input, float boost, float level) noexcept;

        OversampledWaveshaperAt<Factor> waveshaper;
        std::array<OnePole, 2> low, toneFilter;
        Smoother tone;
        float lowCoefficient = 0.0f;
    };

    /// Visit prepared voices in the same order as the oversampling parameter choices.
    template<class Visit>
    void forEachVoice(Visit visit) noexcept
    {
        std::apply([&](auto&... voice)
        {
            std::size_t mode = 0;
            ((visit(voice, weights[mode], mode), ++mode), ...);
        }, voices);
    }

    std::tuple<Voice<2>, Voice<4>, Voice<8>> voices;
    static_assert(std::tuple_size_v<decltype(voices)> == oversamplingChoices.size());
    std::array<Smoother, std::tuple_size_v<decltype(voices)>> weights {};
    Smoother gain, level;
    double rate = 48000;
};
} // namespace cyfrin
