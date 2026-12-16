#pragma once

#include "ui/controls/IconButton.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace cyfrin { class Metronome; class Processor; }

namespace cyfrin::ui
{
/// Message-thread controls for the standalone click and its tempo display.
class MetronomeControls final : public juce::Component
{
public:
    /// Bind the metronome toggle, tempo controls, and click level to standalone Practice.
    explicit MetronomeControls(Processor& processor);
    static constexpr int preferredWidth = 440;
    /// Update visible controls from the current click and tempo state.
    void refresh();
    void resized() override;
    void paint(juce::Graphics& graphics) override;

private:
    Processor& processor;
    Metronome& click;
    IconButton enabled { "Metronome", IconButton::Icon::metronome };
    juce::TextButton tap { "Tap" };
    juce::Slider tempo, volume;
    juce::Label volumeLabel;
    juce::Rectangle<int> beatArea;
    int displayedBeat = 0;
};
} // namespace cyfrin::ui
