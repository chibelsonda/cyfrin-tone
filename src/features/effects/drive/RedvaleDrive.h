#pragma once

#include "core/dsp/CausalOversampler.h"

namespace cyfrin
{
/**
 * @brief One of the two measured Redvale preamp overdrive voices.
 *
 * Each effect slot owns its oversampler and both channel histories. Prepare
 * outside playback. Configure and process from the slot's processing owner.
 */
class RedvaleDrive
{
public:
    /// Select the fixed circuit and its independent parameter IDs.
    enum class Voice { one, two };

    /// Bind this slot to one circuit at construction.
    explicit RedvaleDrive(Voice selectedVoice) noexcept : voice(selectedVoice) {}

    /// Prepare the 8× causal oversampler and the rate-dependent filters at @p sampleRate in Hz.
    void prepare(double sampleRate) noexcept;
    /// Read Drive, Tone, and Level in percent, and snap their ramps when requested.
    void configure(const Values& values, bool immediate) noexcept;
    /// Drive and filter both channels without exchanging their histories or adding rack latency.
    Stereo process(Stereo input) noexcept;

private:
    /// Input coupling, tone and DC histories for one channel at the oversampled rate.
    struct Channel
    {
        OnePole coupling, emphasis, body, tone, peak, dc;
    };

    Voice voice;
    CausalOversampler oversampler;
    std::array<Channel, 2> channels {};
    Smoother drive, tone, level, hiPeak;
    double oversampledRate = 192000.0;
    float couplingCorner = 0.0f, emphasisCorner = 0.0f, bodyCorner = 0.0f, peakCorner = 0.0f, dcCorner = 0.0f;
};
} // namespace cyfrin
