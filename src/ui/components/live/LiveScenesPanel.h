#pragma once

#include "features/presets/LiveScenes.h"
#include "ui/controls/MidiSwitchMenu.h"

namespace cyfrin { class Processor; }

namespace cyfrin::ui
{
/// Displays the scene slots and routes scene save or recall commands to the processor.
class LiveScenesPanel final : public juce::Component
{
public:
    /// Bind scene buttons to the standalone processor and its persistent MIDI assignments.
    explicit LiveScenesPanel(Processor& processor);

    /// Refresh the scene labels and controls from the current rig and stored scenes.
    void refresh(SlotMask installed);
    void resized() override;

private:
    void store(std::size_t index);
    /// Offer rig-specific scene edits alongside the persistent MIDI binding for this slot.
    void showMenu(std::size_t index);
    void report(const juce::String& message);

    Processor& processor;
    juce::Label title;
    std::array<MidiMenuButton, LiveScenes::capacity> buttons;
};
} // namespace cyfrin::ui
