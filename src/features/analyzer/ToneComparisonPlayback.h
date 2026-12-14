#pragma once

#include "features/analyzer/ToneComparison.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <memory>
#include <mutex>
#include <optional>

namespace cyfrin
{
enum class ToneComparisonSide { before, after };

class ToneComparisonPlayback final
{
public:
    void setSampleRate(unsigned rate);
    unsigned sampleRate() const;
    void setClips(std::shared_ptr<const ToneComparison> comparison);
    bool play(ToneComparisonSide side);
    void stop();
    std::optional<ToneComparisonSide> playing() const;

    // Audition at the final output, after live processing and recording taps.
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
