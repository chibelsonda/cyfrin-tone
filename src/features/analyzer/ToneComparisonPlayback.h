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

/// Owns audition clips and publishes prepared playback requests to the audio callback.
class ToneComparisonPlayback final
{
public:
    /// Set the engine playback rate in Hz for future audition preparation.
    void setSampleRate(unsigned rate);
    unsigned sampleRate() const;
    /// Install the before and after comparison audio on the control side.
    void setClips(std::shared_ptr<const ToneComparison> comparison);
    /// Queue playback of the specified side when a prepared clip is available.
    bool play(ToneComparisonSide side);
    /// Request that the callback stop audition playback.
    void stop();
    std::optional<ToneComparisonSide> playing() const;

    // Audition at the final output, after live processing and recording taps.
    /// Render audition audio into the monitor buffer and report whether the comparison transport supplied audio.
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
