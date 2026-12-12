#include "ui/controls/MidiSwitchMenu.h"

namespace cyfrin::ui
{
void MidiMenuButton::mouseDown(const juce::MouseEvent& event)
{
    if (onMenu && event.mods.isPopupMenu())
        onMenu();
    else
        TextButton::mouseDown(event);
}

bool MidiMenuButton::keyPressed(const juce::KeyPress& key)
{
    if (onMenu && key.getKeyCode() == juce::KeyPress::F10Key && key.getModifiers().isShiftDown())
    {
        onMenu();
        return true;
    }
    return TextButton::keyPressed(key);
}

juce::String midiBindingText(MidiSwitches::Binding binding)
{
    if (binding.kind == MidiSwitches::Kind::none)
        return "Unassigned";

    const auto type = binding.kind == MidiSwitches::Kind::controller ? "CC " : "Note ";
    return type + juce::String(binding.number) + (binding.channel > 0 ? " Ch " + juce::String(binding.channel) : "");
}

void addMidiLearnActions(juce::PopupMenu& menu, MidiSwitches& switches, MidiSwitches::Target target,
                         juce::Component& owner)
{
    const auto current = switches.binding(target);
    const auto assigned = current.kind != MidiSwitches::Kind::none;
    const auto expression = MidiSwitches::isExpression(target);
    juce::String label = expression ? "Learn MIDI expression" : "Learn MIDI switch";
    if (assigned)
        label += " (" + midiBindingText(current) + ")";
    const juce::Component::SafePointer<juce::Component> safe(&owner);
    menu.addItem(label, true, switches.learning() == target, [safe, &switches, target]
    {
        if (safe != nullptr)
            switches.learn(target);
    });
    if (assigned)
        menu.addItem(expression ? "Remove expression assignment" : "Remove MIDI assignment", [safe, &switches, target]
        {
            if (safe != nullptr)
                switches.clear(target);
        });
    if (switches.learning() != MidiSwitches::Target::none)
        menu.addItem("Cancel MIDI Learn", [safe, &switches]
        {
            if (safe != nullptr)
                switches.learn(MidiSwitches::Target::none);
        });
}
} // namespace cyfrin::ui
