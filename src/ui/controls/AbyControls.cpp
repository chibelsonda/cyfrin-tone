#include "ui/controls/AbyControls.h"

#include "apps/plugin/Processor.h"
#include "ui/theme/StudioTheme.h"

namespace cyfrin::ui
{
namespace
{
constexpr int labelWidth = 26;
constexpr std::array descriptions { "Play branch A only", "Play branch B only", "Play both branches at the Blend setting" };
}

AbyControls::AbyControls(Processor& processor)
    : attachment(*processor.automation().getParameter(parameters[index(Param::abyMode)].id),
                 [this](float value) { showMode(abyModeFor(value)); })
{
    setTitle("ABY routing");
    for (std::size_t i = 0; i < buttons.size(); ++i)
    {
        auto& button = buttons[i];
        const auto mode = abyModes[i];
        button.setButtonText(abyModeNames[i]);
        button.setTitle(descriptions[i]);
        button.onClick = [this, mode] { attachment.setValueAsCompleteGesture(static_cast<float>(mode)); };
        if (auto* switches = processor.standaloneMidiSwitches())
        {
            button.setTooltip(String(descriptions[i]) + ". Right-click or Shift+F10 for MIDI Learn.");
            button.onMenu = [this, switches, target = &button, mode]
            {
                juce::PopupMenu menu;
                menu.setLookAndFeel(&getLookAndFeel());
                addMidiLearnActions(menu, *switches, MidiSwitches::abyTarget(mode), *this);
                menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target).withDeletionCheck(*this));
            };
        }
        else
            button.setTooltip(descriptions[i]);
        addAndMakeVisible(button);
    }
    attachment.sendInitialUpdate();
}

void AbyControls::showMode(AbyMode mode)
{
    selected = mode;
    for (std::size_t i = 0; i < buttons.size(); ++i)
        buttons[i].setToggleState(abyModes[i] == mode, juce::dontSendNotification);
    if (onModeChange)
        onModeChange(mode);
}

void AbyControls::paint(Graphics& graphics)
{
    drawText(graphics, "ABY", getLocalBounds().withWidth(labelWidth), 11, secondary);
}

void AbyControls::resized()
{
    auto area = getLocalBounds().withTrimmedLeft(labelWidth);
    const auto width = area.getWidth();
    for (std::size_t i = 0; i < buttons.size(); ++i)
    {
        const auto left = static_cast<int>(i) * width / static_cast<int>(buttons.size());
        const auto right = static_cast<int>(i + 1) * width / static_cast<int>(buttons.size());
        buttons[i].setBounds(area.withX(area.getX() + left).withWidth(right - left).reduced(1, 0));
    }
}
} // namespace cyfrin::ui
