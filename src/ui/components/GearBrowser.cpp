#include "ui/components/GearBrowser.h"

#include "ui/theme/StudioTheme.h"

#include <algorithm>

namespace cyfrin::ui
{
namespace
{
void updateCatalog(std::span<std::unique_ptr<GearTile>> tiles, std::size_t model, bool installed, bool active)
{
    for (std::size_t i = 0; i < tiles.size(); ++i)
    {
        const auto selected = installed && i == model;
        tiles[i]->setInstalled(selected);
        tiles[i]->setActive(selected && active);
        tiles[i]->setToggleState(selected, juce::dontSendNotification);
    }
}
} // namespace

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
    pedalTypes.setTitle("Filter pedals by type");
    pedalTypes.addItem("All pedal types", 1);
    for (std::size_t i = 0; i < deviceCategoryNames.size(); ++i)
    {
        auto& label = sectionLabels[i];
        label.setText(deviceCategoryNames[i], juce::dontSendNotification);
        label.setColour(juce::Label::textColourId, secondary);
        label.setFont(font(13.0f, true));
        cards.addChildComponent(label);

        if (isPedalCategory(static_cast<DeviceCategory>(i)))
            pedalTypes.addItem(deviceCategoryNames[i], static_cast<int>(i) + 2);
        for (const auto& device : studioDevices)
            if (index(device.category) == i)
            {
                addTile(primarySlot(device.effect));
                addTile(duplicateSlot(device.effect));
            }
    }
    for (std::size_t i = 0; i < ampTiles.size(); ++i)
    {
        const auto model = static_cast<AmpModel>(i);
        auto tile = std::make_unique<GearTile>(Slot::amp, GearTile::Style::browser);
        tile->setCatalogTile();
        tile->setAmpModel(model);
        tile->onClick = [this, model] { if (onAmpSelect) onAmpSelect(model); };
        cards.addChildComponent(*tile);
        ampTiles[i] = std::move(tile);
    }
    for (const auto& info : cabinetModels)
    {
        auto tile = std::make_unique<GearTile>(Slot::cabinet, GearTile::Style::browser);
        tile->setCatalogTile();
        tile->setCabinetModel(info.model);
        tile->onClick = [this, model = info.model] { if (onCabinetSelect) onCabinetSelect(model); };
        cards.addChildComponent(*tile);
        cabinetTiles[index(info.model)] = std::move(tile);
    }
    pedalTypes.setSelectedId(1, juce::dontSendNotification);
    pedalTypes.onChange = [this]
    {
        scroller.setViewPosition(0, 0);
        refreshCards();
    };
    addChildComponent(pedalTypes);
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
    pedalTypes.setVisible(filter == Filter::pedals);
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
    for (auto& tile : ampTiles)
        tile->setVisible(filter == Filter::amps);
    for (auto& tile : cabinetTiles)
        tile->setVisible(filter == Filter::cabinets);
    const auto chosenType = pedalTypes.getSelectedId();
    for (auto& tile : tiles)
    {
        const auto slot = tile->slot();
        const auto category = studioDevice(slot).category;
        const auto matchesType = chosenType == 1 || chosenType == static_cast<int>(index(category)) + 2;
        const auto matches = filter == Filter::all || (filter == Filter::pedals && isPedalCategory(category) && matchesType);
        const auto installed = included.test(index(slot));
        tile->setInstalled(installed);
        tile->setVisible(matches && (installed || !isDuplicate(slot)));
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
    const auto findSelection = [](const auto& items) -> const GearTile*
    {
        const auto selected = std::ranges::find_if(items, [](const auto& tile)
        {
            return tile != nullptr && tile->isVisible() && tile->getToggleState();
        });
        return selected == items.end() ? nullptr : selected->get();
    };
    const auto* selected = filter == Filter::amps ? findSelection(ampTiles)
                         : filter == Filter::cabinets ? findSelection(cabinetTiles) : findSelection(tiles);
    if (selected == nullptr)
        return;
    const auto bounds = selected->getBounds();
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

void GearBrowser::setAmpModel(Slot slot, AmpModel model)
{
    tiles[index(slot)]->setAmpModel(model);
}

void GearBrowser::setAmpTarget(AmpModel model, bool installed, bool active)
{
    updateCatalog(ampTiles, index(model), installed, active);
}

void GearBrowser::setCabinetModel(Slot slot, CabinetModel model, bool custom)
{
    tiles[index(slot)]->setCabinetModel(model, custom);
}

void GearBrowser::setCabinetTarget(CabinetModel model, bool installed, bool active)
{
    updateCatalog(cabinetTiles, index(model), installed, active);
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
    if (pedalTypes.isVisible())
    {
        pedalTypes.setBounds(area.removeFromTop(28));
        area.removeFromTop(7);
    }
    scroller.setBounds(area);
    if (filter == Filter::amps || filter == Filter::cabinets)
    {
        const auto catalog = filter == Filter::amps ? std::span<std::unique_ptr<GearTile>>(ampTiles)
                                                     : std::span<std::unique_ptr<GearTile>>(cabinetTiles);
        constexpr int height = 76, spacing = 5;
        for (auto& heading : sectionLabels)
            heading.setVisible(false);
        const auto contentsHeight = static_cast<int>(catalog.size()) * (height + spacing) - spacing;
        const auto width = std::max(0, area.getWidth() - (contentsHeight > area.getHeight() ? scroller.getScrollBarThickness() : 0));
        cards.setSize(width, contentsHeight);
        int y = 0;
        for (auto& tile : catalog)
        {
            tile->setBounds(0, y, width, height);
            y += height + spacing;
        }
        revealSelection();
        return;
    }
    std::array<int, deviceCategoryNames.size()> cardsPerCategory {};
    int visible = 0;
    for (const auto& tile : tiles)
        if (tile->isVisible())
        {
            ++cardsPerCategory[index(studioDevice(tile->slot()).category)];
            ++visible;
        }

    const auto categories = static_cast<int>(std::ranges::count_if(cardsPerCategory, [](int count) { return count > 0; }));
    const auto showHeaders = categories > 1;
    constexpr int headingHeight = 23;
    constexpr int cardSpacing = 5;
    const auto headingSpace = showHeaders ? categories * headingHeight : 0;
    const auto availableHeight = area.getHeight() - std::max(visible - 1, 0) * cardSpacing - headingSpace;
    const auto cardHeight = std::clamp(availableHeight / std::max(visible, 1), 66, 76);
    const auto height = headingSpace + std::max(0, visible * (cardHeight + cardSpacing) - cardSpacing);
    const auto width = std::max(0, area.getWidth() - (height > area.getHeight() ? scroller.getScrollBarThickness() : 0));
    cards.setSize(width, height);
    int y = 0;
    for (std::size_t i = 0; i < sectionLabels.size(); ++i)
    {
        auto& heading = sectionLabels[i];
        heading.setVisible(showHeaders && cardsPerCategory[i] > 0);
        if (heading.isVisible())
        {
            heading.setBounds(2, y, std::max(0, width - 2), headingHeight);
            y += headingHeight;
        }
        for (const auto& device : studioDevices)
        {
            if (index(device.category) != i)
                continue;
            for (const auto slot : { primarySlot(device.effect), duplicateSlot(device.effect) })
            {
                auto& tile = *tiles[index(slot)];
                if (tile.isVisible())
                {
                    tile.setBounds(0, y, width, cardHeight);
                    y += cardHeight + cardSpacing;
                }
            }
        }
    }
    revealSelection();
}
} // namespace cyfrin::ui
