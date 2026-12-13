#pragma once

#include "features/presets/LiveScenes.h"
#include "ui/controls/MidiSwitchMenu.h"

namespace cyfrin { class Processor; }

namespace cyfrin::ui
{
class LiveScenesPanel final : public juce::Component
{
public:
    explicit LiveScenesPanel(Processor& processor);

    void refresh(SlotMask installed);
    void resized() override;

private:
    void store(std::size_t index);
    void showMenu(std::size_t index);
    void report(const juce::String& message);

    Processor& processor;
    juce::Label title;
    std::array<MidiMenuButton, LiveScenes::capacity> buttons;
};
} // namespace cyfrin::ui
