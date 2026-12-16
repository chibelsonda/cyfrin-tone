#pragma once

#include "features/midi/MidiSwitches.h"
#include "ui/controls/IconButton.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace cyfrin::ui
{
/// Button that exposes MIDI assignments without replacing its primary click action.
class MidiMenuButton : public IconButton
{
public:
    using IconButton::IconButton;
    void mouseDown(const juce::MouseEvent& event) override;
    bool keyPressed(const juce::KeyPress& key) override;

    std::function<void()> onMenu;
};

juce::String midiBindingText(MidiSwitches::Binding binding);
void addMidiLearnActions(juce::PopupMenu& menu, MidiSwitches& switches, MidiSwitches::Target target,
                         juce::Component& owner);
} // namespace cyfrin::ui
