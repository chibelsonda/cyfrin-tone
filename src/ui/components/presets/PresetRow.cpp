#include "ui/components/presets/PresetRow.h"

#include "ui/theme/StudioTheme.h"

#include <utility>

namespace cyfrin::ui
{
PresetRow::PresetRow(String name, String description, PresetMetadata metadata)
    : Button(std::move(name)), description(std::move(description)), labels(std::move(metadata))
{
    setTitle(getName() + " preset");
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void PresetRow::setAction(String icon, const String& label, std::function<void(juce::Component&)> invoke, bool highlighted)
{
    action.setButtonText(std::move(icon));
    action.setTitle(label);
    action.setTooltip(label);
    action.setColour(juce::TextButton::textColourOffId, highlighted ? accent : foreground);
    action.onClick = [this, invoke = std::move(invoke)] { invoke(action); };
    addAndMakeVisible(action);
}

void PresetRow::resized()
{
    if (action.isVisible())
        action.setBounds(getWidth() - 28, (getHeight() - 24) / 2, 24, 24);
}

/// Draw preset rows directly on the library surface with a left selection marker.
void PresetRow::paintButton(Graphics& graphics, bool hovered, bool down)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto selected = getToggleState();
    if (selected || hovered || down)
    {
        graphics.setColour(selected ? amberDark : raised);
        graphics.fillRect(bounds);
    }
    if (hasKeyboardFocus(true))
        drawOutline(graphics, bounds, 0.0f, accent, focusThickness);
    if (selected)
    {
        graphics.setColour(accent);
        const Rectangle<float> marker(7.0f, bounds.getCentreY() - 8.0f, 2.0f, 16.0f);
        graphics.fillRect(marker);
    }

    auto text = getLocalBounds().reduced(15, 3);
    if (action.isVisible())
        text.removeFromRight(18);
    const auto title = description.isEmpty() ? text : text.removeFromTop(17);
    drawText(graphics, getName(), title, 13, foreground, juce::Justification::centredLeft, true);
    drawText(graphics, description, text, 11, secondary);
}
} // namespace cyfrin::ui
