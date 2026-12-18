#include "ui/components/gear/GearBrowser.h"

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

/// Build and label the view and category controls, then register the catalog cards.
GearBrowser::GearBrowser()
{
    listView.setTitle("Show gear as a list");
    listView.setTooltip(listView.getTitle());
    tilesView.setTitle("Show gear as tiles");
    tilesView.setTooltip(tilesView.getTitle());
    listView.setRadioGroupId(2);
    tilesView.setRadioGroupId(2);
    listView.setToggleState(true, juce::dontSendNotification);
    listView.onClick = [this] { setView(View::list); };
    tilesView.onClick = [this] { setView(View::tiles); };
    addAndMakeVisible(listView);
    addAndMakeVisible(tilesView);
    constexpr std::array<const char*, 4> filterLabels { "Show all gear", "Show amps", "Show pedals", "Show cabinets" };
    for (std::size_t i = 0; i < tabs.size(); ++i)
    {
        auto& tab = tabs[i];
        tab.setTitle(filterLabels[i]);
        tab.setTooltip(filterLabels[i]);
        tab.setRadioGroupId(1);
        tab.onClick = [this, i] { setFilter(static_cast<Filter>(i)); };
        addAndMakeVisible(tab);
    }
    search.setTitle("Search amps, pedals and cabs");
    search.setTextToShowWhenEmpty("Search gear", muted);
    search.setFont(font(13.0f));
    centreTextInput(search, 9);
    search.onTextChange = [this]
    {
        clearSearch.setVisible(search.getText().isNotEmpty());
        refreshCards();
        scroller.setViewPosition(0, 0);
    };
    addAndMakeVisible(search);
    clearSearch.setTitle("Clear gear search");
    clearSearch.onClick = [this]
    {
        search.grabKeyboardFocus();
        search.setText({}, true);
    };
    addChildComponent(clearSearch);

    const auto registerCard = [this](GearTile& tile)
    {
        tile.onDrag = [this, card = &tile](const juce::MouseEvent& event)
        {
            if (!isDragAndDropActive())
                startDragging("gear-browser", card, juce::ScaledImage(), false, nullptr, &event.source);
        };
        cards.addChildComponent(tile);
        tilesByCategory[index(studioDevice(tile.slot()).category)].push_back(&tile);
    };
    const auto addTile = [this, &registerCard](Slot slot)
    {
        auto tile = std::make_unique<GearTile>(slot, GearTile::Style::browserList);
        tile->onClick = [this, slot] { if (onSelect) onSelect(slot); };
        registerCard(*tile);
        tiles[index(slot)] = std::move(tile);
    };
    pedalTypes.setTitle("Filter pedals by type");
    pedalTypes.addItem("All pedal types", 1);
    pedalTypes.addItem("Gates and Noise Control", static_cast<int>(deviceCategoryNames.size()) + 2);
    for (std::size_t i = 0; i < deviceCategoryNames.size(); ++i)
    {
        auto& label = sectionLabels[i];
        label.setText(deviceCategoryNames[i], juce::dontSendNotification);
        label.setColour(juce::Label::textColourId, secondary);
        label.setFont(font(13.0f, true));
        cards.addChildComponent(label);

        if (isPedalCategory(static_cast<DeviceCategory>(i)))
            pedalTypes.addItem(deviceCategoryNames[i], static_cast<int>(i) + 2);
    }
    for (const auto& device : studioDevices)
    {
        addTile(primarySlot(device.effect));
        addTile(duplicateSlot(device.effect));
    }
    for (std::size_t i = 0; i < ampTiles.size(); ++i)
    {
        const auto model = static_cast<AmpModel>(i);
        auto tile = std::make_unique<GearTile>(Slot::amp, GearTile::Style::browserList);
        tile->setCatalogTile();
        tile->getProperties().set("catalogModel", static_cast<int>(model));
        tile->setAmpModel(model);
        tile->onClick = [this, model] { if (onAmpSelect) onAmpSelect(model); };
        registerCard(*tile);
        ampTiles[i] = std::move(tile);
    }
    for (const auto& info : cabinetModels)
    {
        auto tile = std::make_unique<GearTile>(Slot::cabinet, GearTile::Style::browserList);
        tile->setCatalogTile();
        tile->getProperties().set("catalogModel", static_cast<int>(info.model));
        tile->setCabinetModel(info.model);
        tile->onClick = [this, model = info.model] { if (onCabinetSelect) onCabinetSelect(model); };
        registerCard(*tile);
        cabinetTiles[index(info.model)] = std::move(tile);
    }
    pedalTypes.setSelectedId(1, juce::dontSendNotification);
    pedalTypes.onChange = [this]
    {
        scroller.setViewPosition(0, 0);
        refreshCards();
    };
    addChildComponent(pedalTypes);
    noResults.setText("No matching gear", juce::dontSendNotification);
    noResults.setFont(font(12.0f));
    noResults.setColour(juce::Label::textColourId, secondary);
    cards.addChildComponent(noResults);
    scroller.setViewedComponent(&cards, false);
    scroller.setScrollBarsShown(true, false);
    scroller.setScrollBarThickness(8);
    addAndMakeVisible(scroller);
    setFilter(Filter::all);
}

void GearBrowser::setView(View choice)
{
    if (view == choice)
        return;

    view = choice;
    listView.setToggleState(view == View::list, juce::dontSendNotification);
    tilesView.setToggleState(view == View::tiles, juce::dontSendNotification);
    const auto style = view == View::tiles ? GearTile::Style::browserGrid : GearTile::Style::browserList;
    for (const auto& category : tilesByCategory)
        for (auto* tile : category)
            tile->setStyle(style);
    resized();
    if (onViewChange)
        onViewChange(view);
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
    juce::StringArray terms;
    terms.addTokens(search.getText().replaceCharacter(U'×', 'x'), false);
    terms.removeEmptyStrings();
    for (auto& tile : ampTiles)
        tile->setVisible((filter == Filter::all || filter == Filter::amps) && tile->matchesSearch(terms));
    for (auto& tile : cabinetTiles)
        tile->setVisible((filter == Filter::all || filter == Filter::cabinets) && tile->matchesSearch(terms));
    const auto chosenType = pedalTypes.getSelectedId();
    for (auto& tile : tiles)
    {
        const auto slot = tile->slot();
        const auto category = studioDevice(slot).category;
        const auto noiseGroup = chosenType == static_cast<int>(deviceCategoryNames.size()) + 2;
        const auto matchesType = chosenType == 1 || chosenType == static_cast<int>(index(category)) + 2
                              || (noiseGroup && isNoiseControl(effectOf(slot)));
        const auto installed = included.test(index(slot));
        const auto pedal = isPedalCategory(category);
        // Keep direct access to imported assets and both slots in a dual amp or cabinet rig.
        const auto showRackSlot = installed && (customAssets.test(index(slot))
                                             || included.test(index(duplicateSlot(effectOf(slot)))));
        const auto matchesFilter = pedal ? (filter == Filter::all || (filter == Filter::pedals && matchesType))
                                         : (filter == Filter::all && showRackSlot);
        tile->setInstalled(installed);
        tile->setVisible(matchesFilter && (installed || !isDuplicate(slot)) && tile->matchesSearch(terms));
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

void GearBrowser::setCustomAsset(Slot slot, bool custom)
{
    const auto position = index(slot);
    if (customAssets.test(position) != custom)
    {
        if (custom)
            customAssets |= slotBit(slot);
        else
            customAssets &= ~slotBit(slot);
        if (filter == Filter::all && included.test(position))
            refreshCards();
    }
}

void GearBrowser::setAmpModel(Slot slot, AmpModel model, bool custom)
{
    tiles[index(slot)]->setAmpModel(model, custom);
    setCustomAsset(slot, custom);
}

void GearBrowser::setAmpTarget(AmpModel model, bool installed, bool active)
{
    updateCatalog(ampTiles, index(model), installed, active);
}

void GearBrowser::setCabinetModel(Slot slot, CabinetModel model, bool custom)
{
    tiles[index(slot)]->setCabinetModel(model, custom);
    setCustomAsset(slot, custom);
}

void GearBrowser::setCabinetTarget(CabinetModel model, bool installed, bool active)
{
    updateCatalog(cabinetTiles, index(model), installed, active);
}

/// Paint the right dock and the edge shared with the hardware stage and signal chain.
void GearBrowser::paint(Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds());
    drawVerticalDivider(graphics, 0.0f, 0.0f, static_cast<float>(getHeight()));
    auto header = getLocalBounds().reduced(12, 8).removeFromTop(30);
    drawText(graphics, "Gear", header, 19, foreground,
             juce::Justification::centredLeft, true);
}

/// Lay out the icon controls above the search field and fit cards to the selected view.
void GearBrowser::resized()
{
    auto area = getLocalBounds().reduced(8, 8);
    constexpr int gap = 4;
    auto header = area.removeFromTop(35).reduced(0, 3);
    tilesView.setBounds(header.removeFromRight(iconButtonWidth).withHeight(compactButtonHeight));
    header.removeFromRight(gap);
    listView.setBounds(header.removeFromRight(iconButtonWidth).withHeight(compactButtonHeight));
    auto filters = area.removeFromTop(compactButtonHeight);
    for (std::size_t i = 0; i < tabs.size(); ++i)
    {
        const auto remaining = static_cast<int>(tabs.size() - i);
        tabs[i].setBounds(filters.removeFromLeft((filters.getWidth() - (remaining - 1) * gap) / remaining));
        filters.removeFromLeft(gap);
    }

    area.removeFromTop(7);
    auto searchRow = area.removeFromTop(30);
    if (clearSearch.isVisible())
    {
        clearSearch.setBounds(searchRow.removeFromRight(48));
        searchRow.removeFromRight(gap);
    }
    search.setBounds(searchRow);
    area.removeFromTop(7);
    if (pedalTypes.isVisible())
    {
        pedalTypes.setBounds(area.removeFromTop(28));
        area.removeFromTop(7);
    }
    scroller.setBounds(area);
    std::array<int, deviceCategoryNames.size()> cardsPerCategory {};
    const auto isVisible = [](const GearTile* tile) { return tile->isVisible(); };
    int visible = 0;
    for (std::size_t i = 0; i < tilesByCategory.size(); ++i)
    {
        cardsPerCategory[i] = static_cast<int>(std::ranges::count_if(tilesByCategory[i], isVisible));
        visible += cardsPerCategory[i];
    }

    const auto categories = static_cast<int>(std::ranges::count_if(cardsPerCategory, [](int count) { return count > 0; }));
    const auto showHeaders = categories > 1;
    constexpr int headingHeight = 23;
    constexpr int cardSpacing = 6;
    constexpr int minimumTileWidth = 132;
    const auto headingSpace = showHeaders ? categories * headingHeight : 0;
    const auto grid = view == View::tiles;
    const auto gridWidth = area.getWidth() - scroller.getScrollBarThickness();
    const auto columns = grid ? std::max(1, (gridWidth + cardSpacing) / (minimumTileWidth + cardSpacing)) : 1;
    const auto cardHeight = grid ? 176 : 108;
    int rowCount = 0;
    for (const auto count : cardsPerCategory)
        rowCount += (count + columns - 1) / columns;
    constexpr int messageHeight = 25;
    const auto height = visible == 0 ? messageHeight : headingSpace + rowCount * (cardHeight + cardSpacing) - cardSpacing;
    const auto width = std::max(0, area.getWidth() - (height > area.getHeight() ? scroller.getScrollBarThickness() : 0));
    const auto columnWidth = (width - (columns - 1) * cardSpacing) / columns;
    cards.setSize(width, height);
    noResults.setVisible(visible == 0);
    noResults.setBounds(2, 0, std::max(0, width - 2), messageHeight);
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
        int card = 0;
        for (auto* tile : tilesByCategory[i])
            if (tile->isVisible())
            {
                const auto column = card % columns;
                const auto row = card / columns;
                const auto x = column * (columnWidth + cardSpacing);
                tile->setBounds(x, y + row * (cardHeight + cardSpacing),
                                cardsPerCategory[i] == 1 || column == columns - 1 ? width - x : columnWidth,
                                cardHeight);
                ++card;
            }
        y += ((card + columns - 1) / columns) * (cardHeight + cardSpacing);
    }
    if (filter != Filter::all && search.getText().trim().isEmpty())
        revealSelection();
}
} // namespace cyfrin::ui
