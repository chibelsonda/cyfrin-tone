#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace cyfrin { class Metronome; class Processor; }

namespace cyfrin::ui
{
/// Message-thread controls for the standalone click and its tempo display.
class MetronomeControls final : public juce::Component
{
public:
    explicit MetronomeControls(Processor& processor);
    static constexpr int preferredWidth = 582;
    /// Update visible controls from the current click and tempo state.
    void refresh();
    void resized() override;
    void paint(juce::Graphics& graphics) override;

private:
    Processor& processor;
    Metronome& click;
    juce::TextButton enabled { "Metronome" }, tap { "Tap" };
    juce::Slider tempo, volume;
    juce::Label volumeLabel;
    juce::Rectangle<int> beatArea;
    int displayedBeat = 0;
};
} // namespace cyfrin::ui
