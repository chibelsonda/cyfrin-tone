#include "ui/components/GearBrowser.h"

#include "ui/theme/StudioTheme.h"

#include <algorithm>

namespace cyfrin::ui
{
GearBrowser::GearBrowser()
{
    for (std::size_t i = 0; i < tabs.size(); ++i)
    {
        auto& tab = tabs[i];
        tab.setTitle("Show " + tab.getButtonText().toLowerCase() + " gear");
        tab.setRadioGroupId(1);
        tab.onClick = [this, i] { setFilter(static_cast<Filter>(i)); };
        addAndMakeVisible(tab);
    }
    const auto addTile = [this](Slot slot)
    {
        auto tile = std::make_unique<GearTile>(slot, GearTile::Style::browser);
        tile->onClick = [this, slot] { if (onSelect) onSelect(slot); };
        cards.addChildComponent(*tile);
        tiles[index(slot)] = std::move(tile);
    };
    addTile(Slot::amp);
    addTile(Slot::amp2);
    for (const auto slot : defaultRackOrder)
        if (effectOf(slot) != Effect::amp)
            addTile(slot);
    scroller.setViewedComponent(&cards, false);
    scroller.setScrollBarsShown(true, false);
    scroller.setScrollBarThickness(8);
    addAndMakeVisible(scroller);
    setFilter(Filter::all);
}

void GearBrowser::setFilter(Filter choice)
{
    filter = choice;
    tabs[static_cast<std::size_t>(filter)].setToggleState(true, juce::dontSendNotification);
    scroller.setViewPosition(0, 0);
    refreshCards();
}

void GearBrowser::setIncluded(SlotMask mask)
{
    if (included != mask)
    {
        included = mask;
        refreshCards();
    }
}

void GearBrowser::refreshCards()
{
    for (auto& tile : tiles)
    {
        if (tile == nullptr)
            continue;
        const auto slot = tile->slot();
        const auto effect = effectOf(slot);
        const auto isAmp = effect == Effect::amp;
        const auto matches = filter == Filter::all || (filter == Filter::amps && isAmp)
                                                   || (filter == Filter::pedals && !isAmp && effect != Effect::cabinet);
        tile->setVisible(matches && (included & slotBit(slot)) != 0);
    }
    resized();
}

void GearBrowser::setSelected(Slot slot)
{
    for (auto& tile : tiles)
        if (tile != nullptr)
            tile->setToggleState(slot == tile->slot(), juce::dontSendNotification);
    revealSelection();
}

void GearBrowser::revealSelection()
{
    const auto selected = std::find_if(tiles.begin(), tiles.end(), [](const auto& tile)
    {
        return tile != nullptr && tile->isVisible() && tile->getToggleState();
    });
    if (selected == tiles.end())
        return;
    const auto bounds = (*selected)->getBounds();
    const auto top = scroller.getViewPositionY();
    const auto height = scroller.getViewHeight();
    if (bounds.getY() < top)
        scroller.setViewPosition(0, bounds.getY());
    else if (bounds.getBottom() > top + height)
        scroller.setViewPosition(0, bounds.getBottom() - height);
}

void GearBrowser::setActive(Slot slot, bool active)
{
    if (const auto position = index(slot); position < tiles.size() && tiles[position] != nullptr)
        tiles[position]->setActive(active);
}

void GearBrowser::paint(Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds());
    auto header = getLocalBounds().reduced(12, 8).removeFromTop(30);
    drawText(graphics, "Gear", header, 19, foreground,
             juce::Justification::centredLeft, true);
}

void GearBrowser::resized()
{
    auto area = getLocalBounds().reduced(8, 8);
    area.removeFromTop(35);
    auto filters = area.removeFromTop(28);
    constexpr int gap = 4;
    for (std::size_t i = 0; i < tabs.size(); ++i)
    {
        const auto remaining = static_cast<int>(tabs.size() - i);
        tabs[i].setBounds(filters.removeFromLeft((filters.getWidth() - (remaining - 1) * gap) / remaining));
        filters.removeFromLeft(gap);
    }

    area.removeFromTop(9);
    scroller.setBounds(area);
    const auto visible = static_cast<int>(std::count_if(tiles.begin(), tiles.end(),
        [](const auto& tile) { return tile != nullptr && tile->isVisible(); }));
    const auto height = visible > 0 ? visible * 84 - 6 : 0;
    const auto width = std::max(0, area.getWidth() - (height > area.getHeight() ? scroller.getScrollBarThickness() : 0));
    cards.setSize(width, height);
    int y = 0;
    for (auto* tile : cards.getChildren())
    {
        if (tile->isVisible())
        {
            tile->setBounds(0, y, width, 78);
            y += 84;
        }
    }
    revealSelection();
}
} // namespace cyfrin::ui
