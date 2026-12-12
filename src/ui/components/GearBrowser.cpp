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
    search.setTitle("Search amps, pedals and cabs");
    search.setTextToShowWhenEmpty("Search gear", muted);
    search.setFont(font(13.0f));
    search.setIndents(9, 6);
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
        cards.addChildComponent(tile);
        tilesByCategory[index(studioDevice(tile.slot()).category)].push_back(&tile);
    };
    const auto addTile = [this, &registerCard](Slot slot)
    {
        auto tile = std::make_unique<GearTile>(slot, GearTile::Style::browser);
        tile->onClick = [this, slot] { if (onSelect) onSelect(slot); };
        registerCard(*tile);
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
    }
    for (const auto& device : studioDevices)
    {
        addTile(primarySlot(device.effect));
        addTile(duplicateSlot(device.effect));
    }
    for (std::size_t i = 0; i < ampTiles.size(); ++i)
    {
        const auto model = static_cast<AmpModel>(i);
        auto tile = std::make_unique<GearTile>(Slot::amp, GearTile::Style::browser);
        tile->setCatalogTile();
        tile->setAmpModel(model);
        tile->onClick = [this, model] { if (onAmpSelect) onAmpSelect(model); };
        registerCard(*tile);
        ampTiles[i] = std::move(tile);
    }
    for (const auto& info : cabinetModels)
    {
        auto tile = std::make_unique<GearTile>(Slot::cabinet, GearTile::Style::browser);
        tile->setCatalogTile();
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
    const auto searchAll = filter == Filter::all && !terms.isEmpty();
    for (auto& tile : ampTiles)
        tile->setVisible((filter == Filter::amps || searchAll) && tile->matchesSearch(terms));
    for (auto& tile : cabinetTiles)
        tile->setVisible((filter == Filter::cabinets || searchAll) && tile->matchesSearch(terms));
    const auto chosenType = pedalTypes.getSelectedId();
    for (auto& tile : tiles)
    {
        const auto slot = tile->slot();
        const auto category = studioDevice(slot).category;
        const auto matchesType = chosenType == 1 || chosenType == static_cast<int>(index(category)) + 2;
        const auto pedal = isPedalCategory(category);
        const auto matchesFilter = (filter == Filter::all && (!searchAll || pedal))
                                 || (filter == Filter::pedals && pedal && matchesType);
        const auto installed = included.test(index(slot));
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
    constexpr int cardSpacing = 5;
    const auto headingSpace = showHeaders ? categories * headingHeight : 0;
    const auto availableHeight = area.getHeight() - std::max(visible - 1, 0) * cardSpacing - headingSpace;
    const auto cardHeight = filter == Filter::amps || filter == Filter::cabinets
                          ? 76 : std::clamp(availableHeight / std::max(visible, 1), 66, 76);
    constexpr int messageHeight = 25;
    const auto height = visible == 0 ? messageHeight : headingSpace + visible * (cardHeight + cardSpacing) - cardSpacing;
    const auto width = std::max(0, area.getWidth() - (height > area.getHeight() ? scroller.getScrollBarThickness() : 0));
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
        for (auto* tile : tilesByCategory[i])
            if (tile->isVisible())
            {
                tile->setBounds(0, y, width, cardHeight);
                y += cardHeight + cardSpacing;
            }
    }
    if (search.getText().trim().isEmpty())
        revealSelection();
}
} // namespace cyfrin::ui
