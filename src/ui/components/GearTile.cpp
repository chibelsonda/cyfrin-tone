#include "ui/components/GearTile.h"

#include "ui/hardware/PedalArtwork.h"
#include "ui/theme/StudioTheme.h"

#include <algorithm>

namespace cyfrin::ui
{
GearTile::GearTile(Slot slot, Style styleIn)
    : Button(slotTitle(slot)), assetId(studioDevice(slot).assetId),
      description(studioDevice(slot).gearDescription), deviceSlot(slot), style(styleIn)
{
    refreshDescription();
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void GearTile::setActive(bool activeIn)
{
    if (active != activeIn)
    {
        active = activeIn;
        refreshDescription();
        repaint();
    }
}

bool GearTile::matchesSearch(const juce::StringArray& terms) const
{
    if (terms.isEmpty())
        return true;

    const auto name = getName().replaceCharacter(U'×', 'x');
    const String category = deviceCategoryNames[index(studioDevice(deviceSlot).category)];
    return std::ranges::all_of(terms, [&](const String& term)
    {
        return name.containsIgnoreCase(term) || description.containsIgnoreCase(term) || category.containsIgnoreCase(term);
    });
}

void GearTile::setInstalled(bool inChain)
{
    if (installed != inChain)
    {
        installed = inChain;
        refreshDescription();
        repaint();
    }
}

void GearTile::setAmpModel(AmpModel model)
{
    setDevice(studioDevice(deviceSlot, model));
}

void GearTile::setCabinetModel(CabinetModel model, bool custom)
{
    static constexpr StudioDevice external { Effect::cabinet, DeviceCategory::cabinets, nullptr, "Custom IR",
                                             "Imported cabinet impulse response", "Imported WAV" };
    setDevice(custom ? external : cabinetDevices[index(model)]);
}

void GearTile::setDevice(const StudioDevice& device)
{
    const auto title = String::fromUTF8(device.title) + (isDuplicate(deviceSlot) ? " 2" : "");
    if (assetId == device.assetId && getName() == title)
        return;
    assetId = device.assetId;
    description = device.gearDescription;
    setName(title);
    image = {};
    refreshDescription();
    repaint();
}

void GearTile::setCatalogTile()
{
    catalogTile = true;
    refreshDescription();
}

void GearTile::refreshDescription()
{
    setTitle(installed ? "Show " + getName() + (active ? " (enabled)" : " (bypassed)")
                       : catalogTile ? "Select " + getName() : "Add " + getName() + " to the signal chain");
    setTooltip(style == Style::chain ? getTitle() + ". Drag to reorder. Right-click or Shift+F10 for actions."
                                     : getTitle());
}

void GearTile::mouseDown(const juce::MouseEvent& event)
{
    if (onMenu && event.mods.isPopupMenu())
        onMenu();
    else
        Button::mouseDown(event);
}

void GearTile::mouseDrag(const juce::MouseEvent& event)
{
    Button::mouseDrag(event);
    if (onDrag && event.mods.isLeftButtonDown() && !event.mods.isPopupMenu()
        && event.getDistanceFromDragStart() >= 6)
        onDrag(event);
}

bool GearTile::keyPressed(const juce::KeyPress& key)
{
    if (onMenu && key.getKeyCode() == juce::KeyPress::F10Key && key.getModifiers().isShiftDown())
    {
        onMenu();
        return true;
    }
    return Button::keyPressed(key);
}

void GearTile::paintButton(Graphics& graphics, bool hovered, bool pressed)
{
    if (assetId != nullptr && !image.isValid())
    {
        const auto sidebar = style == Style::browser && effectOf(deviceSlot) != Effect::cabinet;
        image = renderPedalArtwork(studioDevice(deviceSlot), PedalArtwork::preview);
        if (!image.isValid())
            image = hardwareImage((String(assetId) + (sidebar ? "_thumb_png" : "_png")).toRawUTF8());
        if (sidebar && !image.isValid())
            image = hardwareImage((String(assetId) + "_png").toRawUTF8());
        const auto longestEdge = std::max(image.getWidth(), image.getHeight());
        constexpr int previewResolution = 256;
        if (longestEdge > previewResolution)
        {
            const auto scale = static_cast<float>(previewResolution) / static_cast<float>(longestEdge);
            image = image.rescaled(juce::roundToInt(static_cast<float>(image.getWidth()) * scale),
                                   juce::roundToInt(static_cast<float>(image.getHeight()) * scale),
                                   juce::Graphics::highResamplingQuality);
        }
    }
    const auto outer = getLocalBounds().toFloat();
    const auto selected = getToggleState();
    const auto focused = hasKeyboardFocus(true);
    const auto browser = style == Style::browser;
    if (pressed || selected || hovered || !browser)
    {
        if (selected)
        {
            const auto highlight = pressed ? amberDark.brighter(0.15f) : amberDark.brighter(0.06f);
            graphics.setGradientFill(juce::ColourGradient(highlight, outer.getTopLeft(), amberDark, outer.getBottomLeft(), false));
        }
        else
            graphics.setColour(pressed || hovered ? raised : recessed);
        graphics.fillRoundedRectangle(outer, controlRadius);
    }
    if (focused || selected)
        drawOutline(graphics, outer, controlRadius, accent.withAlpha(focused ? 1.0f : 0.7f),
                    focused ? focusThickness : dividerThickness);
    else if (browser && !hovered && !pressed)
        drawDivider(graphics, outer.getX() + 8.0f, outer.getRight() - 8.0f, outer.getBottom() - dividerThickness);

    auto area = getLocalBounds().reduced(getWidth() < 66 ? 3 : 8, 6);
    if (browser)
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
    graphics.setOpacity(!installed || active ? 1.0f : 0.57f);
    graphics.drawImage(image, bounds.toFloat().reduced(2.0f), juce::RectanglePlacement::centred);
    graphics.setOpacity(1.0f);
}

void GearTile::drawStatus(Graphics& graphics, Rectangle<int> area) const
{
    if (!installed)
    {
        drawText(graphics, catalogTile ? "Select model" : "+ Add to chain", area, 11, accent);
        return;
    }
    const auto dot = area.removeFromLeft(10).withSizeKeepingCentre(5, 5);
    graphics.setColour(active ? green : muted);
    graphics.fillEllipse(dot.toFloat());
    drawText(graphics, active ? "Enabled" : "Bypassed", area, 10, active ? secondary : muted);
}
} // namespace cyfrin::ui
