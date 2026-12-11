#include "juce/ui/GearTile.h"

#include "juce/ui/StudioTheme.h"

#include <algorithm>

namespace cyfrin::ui
{
GearTile::GearTile(const StudioDevice& device, Style styleIn)
    : Button(device.title), image(hardwareImage((String(device.assetId) + "_png").toRawUTF8())),
      description(device.gearDescription), deviceEffect(device.effect), style(styleIn)
{
    setTitle("Show " + getName() + " (enabled)");
    setTooltip(getTitle());
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void GearTile::setActive(bool activeIn)
{
    if (active != activeIn)
    {
        active = activeIn;
        setTitle("Show " + getName() + (active ? " (enabled)" : " (bypassed)"));
        setTooltip(getTitle());
        repaint();
    }
}

void GearTile::paintButton(Graphics& graphics, bool hovered, bool pressed)
{
    const auto outer = getLocalBounds().toFloat().reduced(0.5f);
    const auto selected = getToggleState();
    const auto focused = hasKeyboardFocus(true);
    graphics.setColour(pressed ? amberDark.brighter(0.11f) : selected ? amberDark : hovered ? raised : recessed);
    graphics.fillRoundedRectangle(outer, 6.0f);
    graphics.setColour(focused || selected ? accent.withAlpha(focused ? 1.0f : 0.75f) : border);
    graphics.drawRoundedRectangle(outer, 6.0f, 1.0f);

    auto area = getLocalBounds().reduced(8, 6);
    if (style == Style::browser)
    {
        auto preview = area.removeFromLeft(std::clamp(area.getWidth() * 46 / 100, 46, 104));
        drawPreview(graphics, preview);
        area.removeFromLeft(8);
        drawText(graphics, getName(), area.removeFromTop(22), 14, foreground,
                 juce::Justification::centredLeft, true);
        drawText(graphics, description, area.removeFromTop(18), 11, secondary);
        drawStatus(graphics, area.removeFromTop(15));
    }
    else
    {
        auto name = area.removeFromBottom(16);
        graphics.setColour(active ? green : muted);
        const auto status = name.removeFromLeft(9).withSizeKeepingCentre(5, 5).toFloat();
        if (active)
            graphics.fillEllipse(status);
        else
            graphics.drawEllipse(status, 1.0f);
        drawText(graphics, getName(), name, 12, active ? foreground : secondary,
                 juce::Justification::centred, true);
        drawPreview(graphics, area);
    }
}

void GearTile::drawPreview(Graphics& graphics, Rectangle<int> bounds) const
{
    if (!image.isValid())
        return;
    graphics.setOpacity(active ? 1.0f : 0.57f);
    graphics.drawImage(image, bounds.toFloat().reduced(2.0f), juce::RectanglePlacement::centred);
    graphics.setOpacity(1.0f);
}

void GearTile::drawStatus(Graphics& graphics, Rectangle<int> area) const
{
    const auto dot = area.removeFromLeft(10).withSizeKeepingCentre(5, 5);
    graphics.setColour(active ? green : muted);
    graphics.fillEllipse(dot.toFloat());
    drawText(graphics, active ? "Enabled" : "Bypassed", area, 10, active ? secondary : muted);
}
} // namespace cyfrin::ui
