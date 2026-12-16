#include "ui/components/live/LiveScenesPanel.h"

#include "apps/plugin/Processor.h"
#include "ui/theme/StudioTheme.h"

#include <algorithm>

namespace cyfrin::ui
{
namespace
{
juce::String sceneLabel(std::size_t index)
{
    return juce::String::charToString(static_cast<juce::juce_wchar>('A' + index));
}
} // namespace

LiveScenesPanel::LiveScenesPanel(Processor& owner) : processor(owner)
{
    title.setText("Scenes", juce::dontSendNotification);
    title.setFont(font(13.0f));
    title.setColour(juce::Label::textColourId, secondary);
    addAndMakeVisible(title);

    for (std::size_t i = 0; i < buttons.size(); ++i)
    {
        auto& button = buttons[i];
        button.onClick = [this, i]
        {
            if (!processor.liveScenes().slots[i])
                store(i);
            else if (!processor.recallLiveScene(i))
                report("The current rig has none of the effects captured in this scene.");
            refresh(processor.routingState().chain.included);
        };
        button.onMenu = [this, i] { showMenu(i); };
        addAndMakeVisible(button);
    }
    refresh(processor.routingState().chain.included);
}

void LiveScenesPanel::refresh(SlotMask installed)
{
    const auto scenes = processor.liveScenes();
    const auto& switches = *processor.standaloneMidiSwitches();
    for (std::size_t i = 0; i < buttons.size(); ++i)
    {
        auto& button = buttons[i];
        const auto& scene = scenes.slots[i];
        const auto label = (scene ? "Scene " : "Store ") + sceneLabel(i);
        if (button.getButtonText() != label)
        {
            button.setButtonText(label);
            button.setTitle(scene ? "Recall " + label : label + " from the current effect switches");
        }
        const auto target = MidiSwitches::liveSceneTarget(i);
        const auto binding = switches.binding(target);
        auto tooltip = juce::String(scene ? "Recall the saved switches." : "Store the current effect switches in this scene.");
        if (switches.learning() == target)
            tooltip += "\nPress the MIDI footswitch to assign it.";
        else if (binding.kind != MidiSwitches::Kind::none)
            tooltip += "\n" + midiBindingText(binding);
        tooltip += "\nRight-click or press Shift+F10 for scene and MIDI options.";
        button.setTooltip(tooltip);
        button.setToggleState(scene && scenes.selected == i && processor.matchesLiveScene(*scene, installed),
                              juce::dontSendNotification);
    }
}

void LiveScenesPanel::resized()
{
    auto area = getLocalBounds();
    title.setBounds(area.removeFromLeft(62));
    constexpr int gap = 6;
    const auto width = (area.getWidth() - 3 * gap) / static_cast<int>(buttons.size());
    for (auto& button : buttons)
    {
        button.setBounds(area.removeFromLeft(width));
        area.removeFromLeft(gap);
    }
}

void LiveScenesPanel::store(std::size_t index)
{
    if (!processor.storeLiveScene(index))
        report("Add an effect to the rig before storing a scene.");
}

void LiveScenesPanel::showMenu(std::size_t index)
{
    const SafePointer<LiveScenesPanel> safe(this);
    const auto existing = processor.liveScenes().slots[index].has_value();
    const auto reference = processor.activePresetReference();
    juce::PopupMenu menu;
    menu.setLookAndFeel(&getLookAndFeel());
    menu.addItem(existing ? "Replace with current switches" : "Store current switches", [safe, index, reference]
    {
        if (safe && safe->processor.activePresetReference() == reference)
        {
            safe->store(index);
            safe->refresh(safe->processor.routingState().chain.included);
        }
    });
    if (existing)
        menu.addItem("Clear scene " + sceneLabel(index), [safe, index, reference]
        {
            if (safe && safe->processor.activePresetReference() == reference)
            {
                safe->processor.clearLiveScene(index);
                safe->refresh(safe->processor.routingState().chain.included);
            }
        });
    menu.addSeparator();
    addMidiLearnActions(menu, *processor.standaloneMidiSwitches(), MidiSwitches::liveSceneTarget(index), *this);
    auto& button = buttons[index];
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&button).withDeletionCheck(*this));
}

void LiveScenesPanel::report(const juce::String& message)
{
    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Live scenes", message, {}, this);
}
} // namespace cyfrin::ui
