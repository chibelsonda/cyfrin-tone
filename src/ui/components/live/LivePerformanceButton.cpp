#include "ui/components/live/LivePerformanceButton.h"

#include "ui/theme/StudioTheme.h"

#include <utility>

namespace cyfrin::ui
{
LivePerformanceButton::LivePerformanceButton(bool isPreset) : preset(isPreset) {}

void LivePerformanceButton::update(const String& title, const String& description, bool active, String details)
{
    if (getButtonText() == title && subtitle == description && getToggleState() == active && getTooltip() == details)
        return;
    setButtonText(title);
    subtitle = description;
    setTitle(title + ", " + description);
    setToggleState(active, juce::dontSendNotification);
    setTooltip(std::move(details));
    repaint();
}

void LivePerformanceButton::addEditAction(const String& title, std::function<void(juce::Component&)> open)
{
    edit.setTitle(title);
    edit.setTooltip(title);
    edit.onClick = [this, open = std::move(open)] { open(edit); };
    onMenu = [this] { edit.onClick(); };
    addAndMakeVisible(edit);
}

void LivePerformanceButton::resized()
{
    if (edit.isVisible())
        edit.setBounds(getWidth() - 36, (getHeight() - 26) / 2, 26, 26);
}

void LivePerformanceButton::paintButton(Graphics& graphics, bool highlighted, bool down)
{
    const auto active = getToggleState();
    getLookAndFeel().drawButtonBackground(graphics, *this, active ? amberDark : raised, highlighted, down);
    if (active)
        drawOutline(graphics, getLocalBounds().toFloat(), controlRadius, accent);

    auto label = getLocalBounds().reduced(15, 0).withSizeKeepingCentre(getWidth() - 30, preset ? 43 : 51);
    if (edit.isVisible())
        label.removeFromRight(30);
    const auto statusColour = active ? accent : secondary;
    drawText(graphics, getButtonText(), label.removeFromTop(preset ? 25 : 31), preset ? 17.0f : 21.0f,
             foreground, juce::Justification::centredLeft, true);
    if (!preset)
    {
        const auto indicator = label.removeFromLeft(16).withSizeKeepingCentre(8, 8).toFloat();
        graphics.setColour(active ? green : muted);
        graphics.fillEllipse(indicator);
    }
    drawText(graphics, subtitle, label, preset ? 11.0f : 13.0f, statusColour);
}
} // namespace cyfrin::ui
