#include "ui/components/gear/GearTile.h"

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

void GearTile::setStyle(Style next)
{
    if (style != next)
    {
        style = next;
        repaint();
    }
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
        return name.containsIgnoreCase(term) || description.containsIgnoreCase(term) || category.containsIgnoreCase(term)
            || (isNoiseControl(effectOf(deviceSlot)) && String("Gates and Noise Control").containsIgnoreCase(term));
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

void GearTile::setAmpModel(AmpModel model, bool custom)
{
    static constexpr StudioDevice capture { Effect::amp, DeviceCategory::amps, nullptr, "NAM Capture",
                                            "Imported Neural Amp Modeler capture", "Imported NAM capture" };
    setDevice(custom ? capture : studioDevice(deviceSlot, model));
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
                                     : getTitle() + "\n" + description);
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

void GearTile::prepareArtwork()
{
    const auto browser = style != Style::chain;
    if (assetId != nullptr && !image.isValid())
    {
        image = renderPedalArtwork(studioDevice(deviceSlot), PedalArtwork::preview, 288);
        if (!image.isValid())
            image = assembledHardwareImage(assetId);
        if (browser && !image.isValid())
            image = hardwareImage((String(assetId) + "_thumb_png").toRawUTF8());
        const auto longestEdge = std::max(image.getWidth(), image.getHeight());
        const auto previewResolution = browser ? 320 : 360;
        if (longestEdge > previewResolution)
        {
            const auto scale = static_cast<float>(previewResolution) / static_cast<float>(longestEdge);
            image = image.rescaled(juce::roundToInt(static_cast<float>(image.getWidth()) * scale),
                                   juce::roundToInt(static_cast<float>(image.getHeight()) * scale),
                                   juce::Graphics::highResamplingQuality);
        }
    }
}

juce::Rectangle<int> GearTile::chainLabelBounds() const
{
    return getLocalBounds().reduced(chainLabelMargin).removeFromBottom(chainLabelHeight);
}

juce::Rectangle<float> GearTile::chainArtworkBounds() const
{
    auto preview = getLocalBounds().reduced(chainArtworkPadding);
    preview.setHeight(std::max(0, chainLabelBounds().getY() - preview.getY() - chainLabelMargin));
    const auto area = preview.toFloat();
    if (!image.isValid())
        return area.withSizeKeepingCentre(std::min(area.getWidth(), 78.0f), std::min(area.getHeight(), 52.0f));
    return juce::RectanglePlacement().appliedTo(image.getBounds().toFloat(), area);
}

/// Place hardware artwork directly on the routing lane with feedback anchored to the selected device.
void GearTile::paintChainButton(Graphics& graphics, bool hovered, bool pressed)
{
    const auto art = chainArtworkBounds();
    if (image.isValid())
    {
        graphics.setOpacity(active ? 1.0f : 0.57f);
        graphics.drawImage(image, art, juce::RectanglePlacement::stretchToFit);
        graphics.setOpacity(1.0f);
    }
    else
    {
        graphics.setColour(recessed);
        graphics.fillRect(art);
        drawOutline(graphics, art, 0.0f, border);
    }

    const auto labelSize = getWidth() >= 108 ? 13.0f : 12.0f;
    const auto label = getName();
    const auto labelWidth = juce::GlyphArrangement::getStringWidthInt(font(labelSize, true), label);
    auto name = chainLabelBounds();
    name = name.withSizeKeepingCentre(std::min(name.getWidth(), labelWidth + 24), name.getHeight());
    const auto selected = getToggleState();
    const auto focused = hasKeyboardFocus(true);
    if (selected || hovered || pressed)
    {
        graphics.setColour(selected ? amberDark : raised);
        graphics.fillRect(name);
    }
    if (focused)
        drawOutline(graphics, name.toFloat(), 0.0f, accent, focusThickness);
    else if (selected)
        drawOutline(graphics, art.expanded(2.0f), 0.0f, accent.withAlpha(0.8f));
    auto text = name.reduced(5, 0);
    const auto status = text.removeFromLeft(9).withSizeKeepingCentre(5, 5).toFloat();
    graphics.setColour(active ? green : muted);
    if (active)
        graphics.fillEllipse(status);
    else
        graphics.drawEllipse(status, 1.0f);
    drawText(graphics, label, text, labelSize, active ? foreground : secondary, juce::Justification::centred, true);
}

/// Draw both catalog layouts on the browser surface, preserving a separate keyboard focus indicator.
void GearTile::paintButton(Graphics& graphics, bool hovered, bool pressed)
{
    prepareArtwork();
    if (style == Style::chain)
    {
        paintChainButton(graphics, hovered, pressed);
        return;
    }

    const auto grid = style == Style::browserGrid;
    const auto outer = getLocalBounds().toFloat();
    const auto selected = getToggleState();
    const auto focused = hasKeyboardFocus(true);
    if (selected || hovered || pressed)
    {
        graphics.setColour(selected ? amberDark : raised);
        graphics.fillRect(outer);
    }
    if (selected)
    {
        graphics.setColour(accent);
        graphics.fillRect(outer.withWidth(2.0f));
    }
    if (focused)
        drawOutline(graphics, outer, 0.0f, accent, focusThickness);
    else if (!grid && !selected)
        drawDivider(graphics, outer.getX() + 8.0f, outer.getRight() - 8.0f, outer.getBottom() - dividerThickness);

    auto area = getLocalBounds().reduced(getWidth() < 66 ? 3 : 6, grid ? 4 : 6);
    if (grid)
    {
        drawStatus(graphics, area.removeFromBottom(17));
        drawText(graphics, getName(), area.removeFromBottom(20), 14, selected ? accent : foreground,
                 juce::Justification::centredLeft, true);
        drawPreview(graphics, area.withTrimmedBottom(4));
    }
    else
    {
        auto preview = area.removeFromLeft(std::clamp(area.getWidth() * 49 / 100, 46, 154));
        drawPreview(graphics, preview);
        area.removeFromLeft(8);
        area = area.withSizeKeepingCentre(area.getWidth(), 55);
        drawText(graphics, getName(), area.removeFromTop(22), 14, foreground,
                 juce::Justification::centredLeft, true);
        drawText(graphics, description, area.removeFromTop(18), 11, secondary);
        drawStatus(graphics, area.removeFromTop(15));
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
