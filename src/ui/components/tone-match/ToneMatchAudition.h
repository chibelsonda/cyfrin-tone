#pragma once

#include "features/analyzer/ToneComparisonPlayback.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <stop_token>

namespace cyfrin { class Processor; }

namespace cyfrin::ui
{
/// Starts and stops before and after tone audition clips through the processor transport.
class ToneMatchAudition final : public juce::Component, private juce::Timer
{
public:
    using Render = std::function<ToneComparison(unsigned, std::stop_token)>;

    ToneMatchAudition(Processor& processor, juce::ThreadPool& worker);
    /// Install comparison audio associated with the current review.
    void setSource(Render source, juce::String name = "calibrated rig");
    /// Clear the current comparison and disable its audition controls.
    void clear();
    void stop();
    void resized() override;

private:
    void play(ToneComparisonSide side);
    void setStatus(const juce::String& text, bool error = false);
    void timerCallback() override;
    void refreshControls();

    Processor& processor;
    juce::ThreadPool& worker;
    Render render;
    std::shared_ptr<std::stop_source> request;
    ToneComparisonSide requestedSide = ToneComparisonSide::before;
    juce::TextButton before { "Play A" }, after { "Play B" }, stopButton { "Stop" };
    juce::Label status;
    juce::String comparisonName;
};
} // namespace cyfrin::ui
