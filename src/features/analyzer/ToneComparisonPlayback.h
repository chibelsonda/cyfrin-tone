#pragma once

#include "features/analyzer/ToneComparison.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <memory>
#include <mutex>
#include <optional>

namespace cyfrin
{
/// Select the original or adjusted comparison clip.
enum class ToneComparisonSide { before, after };

/**
 * @brief Shares one post-rig audition transport among Studio workspaces.
 * The control side owns clip replacement and disposal. The callback attempts
 * the control lock once per block and leaves live output in place if it is busy.
 */
class ToneComparisonPlayback final
{
public:
    /// Set the monitor rate in Hz, or zero when stopped, and reset playback and fades.
    void setSampleRate(unsigned rate);
    /// Read the current monitor rate in Hz on the control side.
    unsigned sampleRate() const;
    /**
     * @brief Start a prepared pair or crossfade to its other side at the current playhead.
     * @param comparison Immutable A/B clips at the monitor rate with equal, nonzero frame counts.
     * @param side Clip to audition.
     * @return False when the monitor or clips are unavailable or incompatible.
     * @note Call on the control side, which can take the lock and release replaced clip storage.
     */
    bool play(std::shared_ptr<const ToneComparison> comparison, ToneComparisonSide side);
    /// Fade back to the live output if the caller's pair still owns playback.
    void stop(const ToneComparison* comparison);
    /// Remove the caller's pair when its result is discarded, releasing audio outside the callback.
    void clear(const ToneComparison* comparison);
    /// Report the active side only for the caller's pair.
    std::optional<ToneComparisonSide> playing(const ToneComparison* comparison) const;

    /// Blend prepared audio into the monitor after the recording taps. Return true if the block enters the audition path.
    bool render(juce::AudioBuffer<float>& output) noexcept;

private:
    mutable std::mutex control;
    std::shared_ptr<const ToneComparison> clips;
    std::optional<ToneComparisonSide> side;
    juce::SmoothedValue<float> clipBlend, monitorBlend;
    std::size_t cursor = 0;
    unsigned rate = 0;
};
} // namespace cyfrin
