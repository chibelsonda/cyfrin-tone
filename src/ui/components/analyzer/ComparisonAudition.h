#pragma once

#include "features/analyzer/ToneComparisonPlayback.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <stop_token>

namespace cyfrin { class Processor; }

namespace cyfrin::ui
{
/// Owns a workspace's prepared A/B audio and hands it to the shared monitor transport on the message thread.
class ComparisonAudition final : public juce::Component, private juce::Timer
{
public:
    /// Worker operation that prepares both clips at a monitor rate in Hz and accepts cancellation.
    using Render = std::function<ToneComparison(unsigned, std::stop_token)>;

    /// Bind the buttons to a processor and a worker pool that both outlive the component.
    ComparisonAudition(Processor& processor, juce::ThreadPool& worker);
    /// Cancel preparation and clear this component's clips from the monitor transport.
    ~ComparisonAudition() override;
    /// Install a worker render function and the labels for the current comparison.
    void setSource(Render source, juce::String name = "calibrated rig", juce::String reference = "current rig");
    /// Clear the current comparison and disable its audition controls.
    void clear();
    /// Cancel preparation or fade this component's comparison back to the live monitor.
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
    std::shared_ptr<const ToneComparison> prepared;
    ToneComparisonSide requestedSide = ToneComparisonSide::before;
    juce::TextButton before { "Play A" }, after { "Play B" }, stopButton { "Stop" };
    juce::Label status;
    juce::String referenceName, comparisonName, ready;
};
} // namespace cyfrin::ui
