#include "ui/components/presets/PresetLibrary.h"

#include "core/parameters/Preset.h"
#include "ui/components/presets/PresetRow.h"
#include "ui/theme/StudioTheme.h"

#include <algorithm>
#include <utility>

namespace cyfrin::ui
{
PresetLibrary::PresetLibrary(const RecentPresets* history, std::function<juce::PopupMenu()> midiProgramsMenu)
    : recentPresets(history), createMidiProgramsMenu(std::move(midiProgramsMenu))
{
    presetActions.setTitle("Preset actions");
    presetActions.setColour(juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    setMidiProgramError({});
    presetActions.onClick = [this] { showPresetActions(); };
    addAndMakeVisible(presetActions);

    search.setTitle("Search presets");
    search.setTextToShowWhenEmpty("Search presets", muted);
    search.setFont(font(13.0f));
    centreTextInput(search, 9);
    const auto filterChanged = [this]
    {
        scroller.setViewPosition(0, 0);
        resized();
        repaint();
    };
    search.onTextChange = filterChanged;
    addAndMakeVisible(search);
    filters.onChange = filterChanged;
    addChildComponent(filters);

    for (std::size_t i = 0; i < tabs.size(); ++i)
    {
        tabs[i].setToggleState(i == indexOf(activeTab), juce::dontSendNotification);
        tabs[i].onClick = [this, i] { showTab(static_cast<Tab>(i)); };
        addAndMakeVisible(tabs[i]);
    }
    configureArtistFilter();
    artistFilter.onChange = filterChanged;
    addPreset.setTitle("Add a saved preset to favorites");
    addPreset.onClick = [this] { if (onChooseFavorite) onChooseFavorite(); };
    addChildComponent(addPreset);
    saveUser.setTitle("Save the current rig to the user preset folder");
    saveUser.onClick = [this]
    {
        if (!captureRig)
            return;
        requestName("Save user preset", currentPreset, "Save", [this](const String& name)
        {
            juce::File saved;
            const auto result = userPresets.save(name, captureRig(), saved);
            if (result.wasOk())
                revealUserPreset(saved);
            return result;
        });
    };
    addChildComponent(saveUser);
    openFolder.setTitle("Open the user preset folder");
    openFolder.setTooltip("Open the user preset folder");
    openFolder.onClick = [this]
    {
        const auto& folder = userPresetDirectory();
        if (!folder.createDirectory().wasOk() || !folder.startAsProcess())
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                "Unable to open the preset folder", folder.getFullPathName(), {}, this);
    };
    addChildComponent(openFolder);

    scroller.setViewedComponent(&list, false);
    scroller.setScrollBarsShown(true, false);
    scroller.setScrollBarThickness(6);
    addAndMakeVisible(scroller);

    const auto presets = studioPresets();
    for (std::size_t i = 0; i < presets.size(); ++i)
        addFactoryRow(i, Tab::factory);
    refreshFactoryFavorites();
}

PresetLibrary::~PresetLibrary() = default;

void PresetLibrary::showTab(Tab next)
{
    activeTab = next;
    for (std::size_t i = 0; i < tabs.size(); ++i)
        tabs[i].setToggleState(indexOf(next) == i, juce::dontSendNotification);
    addPreset.setVisible(next == Tab::favorites);
    saveUser.setVisible(next == Tab::user);
    openFolder.setVisible(next == Tab::user);
    filters.setVisible(next == Tab::user);
    const auto showArtists = next == Tab::factory && artistFilter.getNumItems() > 1;
    artistFilter.setVisible(showArtists);
    artistLabel.setVisible(showArtists);
    scroller.setViewPosition(0, 0);
    switch (next)
    {
        case Tab::factory:
            refreshFactoryFavorites();
            resized();
            repaint();
            break;
        case Tab::user: refreshUserPresets(); break;
        case Tab::favorites: refreshFavorites(); break;
        case Tab::recent: refreshRecentPresets(); break;
        case Tab::count: break;
    }
}

void PresetLibrary::updateRecentPresets(unsigned revision)
{
    if (recentRevision == revision)
        return;
    recentRevision = revision;
    if (activeTab == Tab::recent)
    {
        const auto& recentRows = rows[indexOf(Tab::recent)];
        const auto rowHadFocus = std::ranges::any_of(recentRows, [](const auto& row) { return row->hasKeyboardFocus(false); });
        scroller.setViewPosition(0, 0);
        refreshRecentPresets();
        if (rowHadFocus)
            for (const auto& row : recentRows)
                if (row->isShowing())
                {
                    row->grabKeyboardFocus();
                    break;
                }
    }
}

void PresetLibrary::revealUserPreset(const juce::File& file)
{
    search.clear();
    showTab(Tab::user);
    const auto name = userPresets.displayName(file);
    for (const auto& row : rows[indexOf(Tab::user)])
        if (row->getName() == name)
        {
            if (!row->isVisible())
            {
                filters.reset();
                resized();
                repaint();
            }
            revealRow(*row);
            row->grabKeyboardFocus();
            break;
        }
}

void PresetLibrary::setMidiProgramError(const String& error)
{
    const auto tooltip = error.isEmpty() ? String("Preset actions") : "Preset actions\n" + error;
    if (presetActions.getTooltip() == tooltip)
        return;
    presetActions.setTooltip(tooltip);
    presetActions.setColour(juce::TextButton::textColourOffId, error.isEmpty() ? foreground : accent);
}

void PresetLibrary::setCurrent(const String& name)
{
    currentPreset = name;
    for (auto& row : rows[indexOf(Tab::factory)])
        row->setToggleState(row->getName() == name, juce::dontSendNotification);
    revealCurrent();
}

void PresetLibrary::revealCurrent()
{
    if (activeTab != Tab::factory)
        return;

    for (const auto& row : rows[indexOf(Tab::factory)])
    {
        if (!row->isVisible() || !row->getToggleState())
            continue;
        revealRow(*row);
        break;
    }
}

void PresetLibrary::revealRow(const PresetRow& row)
{
    const auto top = scroller.getViewPositionY();
    const auto height = scroller.getViewHeight();
    if (row.getY() < top)
        scroller.setViewPosition(0, row.getY());
    else if (row.getBottom() > top + height)
        scroller.setViewPosition(0, row.getBottom() - height);
}

/// Paint the left dock surface and the edge shared with the device editor.
void PresetLibrary::paint(Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds());
    drawVerticalDivider(graphics, static_cast<float>(getWidth()) - dividerThickness, 0.0f, static_cast<float>(getHeight()));
    auto header = getLocalBounds().reduced(9, 8).removeFromTop(desktopButtonHeight);
    header.removeFromRight(compactButtonHeight + 6);
    header.removeFromLeft(3);
    drawText(graphics, "Presets", header, 19, foreground, juce::Justification::centredLeft, true);
    if (emptyResult)
    {
        const auto index = indexOf(activeTab);
        constexpr std::array emptyLabels { "No matching presets", "No saved user presets", "No favorites yet",
                                           "No recent presets yet" };
        const auto label = errors[index].isNotEmpty() ? errors[index]
            : rows[index].empty() ? String(emptyLabels[index]) : String("No matching presets");
        const auto area = scroller.getBounds().withHeight(42).reduced(4, 0);
        graphics.setColour(secondary);
        graphics.setFont(font(12.0f));
        graphics.drawFittedText(label, area, juce::Justification::centredLeft, 2);
    }
}

void PresetLibrary::resized()
{
    auto body = getLocalBounds().reduced(9, 8);
    auto header = body.removeFromTop(desktopButtonHeight);
    presetActions.setBounds(header.removeFromRight(compactButtonHeight)
                                  .withSizeKeepingCentre(compactButtonHeight, compactButtonHeight));
    body.removeFromTop(6);
    search.setBounds(body.removeFromTop(30));
    body.removeFromTop(6);
    constexpr int tabHeight = 22;
    constexpr int tabGap = 4;
    auto tabBar = body.removeFromTop(tabHeight);
    if (tabBar.getWidth() >= 176)
    {
        const auto widths = tabBar.getWidth() - 3 * tabGap;
        tabs[indexOf(Tab::factory)].setBounds(tabBar.removeFromLeft(widths * 28 / 100));
        tabBar.removeFromLeft(tabGap);
        tabs[indexOf(Tab::user)].setBounds(tabBar.removeFromLeft(widths * 17 / 100));
        tabBar.removeFromLeft(tabGap);
        tabs[indexOf(Tab::favorites)].setBounds(tabBar.removeFromLeft(widths * 32 / 100));
        tabBar.removeFromLeft(tabGap);
        tabs[indexOf(Tab::recent)].setBounds(tabBar);
    }
    else
    {
        const auto buttonWidth = (tabBar.getWidth() - tabGap) / 2;
        tabs[indexOf(Tab::factory)].setBounds(tabBar.removeFromLeft(buttonWidth));
        tabBar.removeFromLeft(tabGap);
        tabs[indexOf(Tab::user)].setBounds(tabBar);
        body.removeFromTop(tabGap);
        tabBar = body.removeFromTop(tabHeight);
        tabs[indexOf(Tab::favorites)].setBounds(tabBar.removeFromLeft(buttonWidth));
        tabBar.removeFromLeft(tabGap);
        tabs[indexOf(Tab::recent)].setBounds(tabBar);
    }
    if (artistFilter.isVisible())
    {
        body.removeFromTop(4);
        auto artistRow = body.removeFromTop(22);
        artistLabel.setBounds(artistRow.removeFromLeft(38));
        artistFilter.setBounds(artistRow);
    }
    else if (activeTab == Tab::favorites)
    {
        body.removeFromTop(4);
        addPreset.setBounds(body.removeFromTop(26));
    }
    else if (activeTab == Tab::user)
    {
        body.removeFromTop(4);
        auto actions = body.removeFromTop(26);
        openFolder.setBounds(actions.removeFromRight(49));
        actions.removeFromRight(4);
        saveUser.setBounds(actions);
        body.removeFromTop(4);
        filters.setBounds(body.removeFromTop(PresetFilters::height));
    }
    body.removeFromTop(4);
    const auto query = search.getText().trim();
    const auto artist = activeTab == Tab::factory && artistFilter.getSelectedId() > allArtists
        ? artistFilter.getText() : String {};
    const auto catalog = studioPresets();
    constexpr auto rowHeight = 36;
    int contentsHeight = 0;
    const auto& activeRows = rows[indexOf(activeTab)];
    for (const auto& group : rows)
        if (&group != &activeRows)
            for (const auto& row : group)
                row->setVisible(false);
    for (std::size_t i = 0; i < activeRows.size(); ++i)
    {
        const auto& row = activeRows[i];
        const auto searchMatches = query.isEmpty() || row->getName().containsIgnoreCase(query)
                                                   || row->subtitle().containsIgnoreCase(query);
        const auto artistMatches = artist.isEmpty() || artist == catalog[i].artist;
        const auto matches = searchMatches && artistMatches && (activeTab != Tab::user || filters.accepts(row->metadata()));
        row->setVisible(matches);
        if (matches)
        {
            row->setTopLeftPosition(0, contentsHeight + 1);
            contentsHeight += rowHeight;
        }
    }
    emptyResult = contentsHeight == 0;
    const auto width = std::max(0, body.getWidth() - (contentsHeight > body.getHeight() ? scroller.getScrollBarThickness() : 0));
    scroller.setBounds(body);
    list.setSize(width, contentsHeight);
    for (const auto& row : activeRows)
        row->setSize(width, rowHeight - 2);
    revealCurrent();
}
} // namespace cyfrin::ui
