#include "ui/components/presets/PresetLibrary.h"

#include "core/parameters/Preset.h"
#include "features/midi/MidiPresetPrograms.h"
#include "ui/components/presets/PresetRow.h"
#include "ui/theme/StudioTheme.h"

#include <algorithm>
#include <utility>

namespace cyfrin::ui
{
void PresetLibrary::configureArtistFilter()
{
    juce::StringArray artists;
    for (const auto& preset : studioPresets())
        if (*preset.artist != '\0')
            artists.addIfNotAlreadyThere(String::fromUTF8(preset.artist));
    artists.sortNatural();

    artistLabel.setText("Artist", juce::dontSendNotification);
    artistLabel.setFont(font(12.0f));
    artistLabel.setColour(juce::Label::textColourId, secondary);
    artistLabel.setBorderSize({});
    artistFilter.setTitle("Filter factory presets by artist");
    artistFilter.addItem("All presets", allArtists);
    artistFilter.addItemList(artists, allArtists + 1);
    artistFilter.setSelectedId(allArtists, juce::dontSendNotification);
    const auto showArtists = !artists.isEmpty();
    addChildComponent(artistLabel);
    addChildComponent(artistFilter);
    artistLabel.setVisible(showArtists);
    artistFilter.setVisible(showArtists);
}

void PresetLibrary::addFactoryRow(std::size_t presetIndex, Tab target)
{
    const auto& preset = studioPresets()[presetIndex];
    auto category = String::fromUTF8(preset.category);
    if (*preset.artist != '\0')
        category = String::fromUTF8(preset.artist) + " / " + category;
    if (target != Tab::factory)
        category = String::fromUTF8("Factory · ") + category;
    auto row = std::make_unique<PresetRow>(String::fromUTF8(preset.name), category);
    if (target == Tab::factory && createMidiProgramsMenu && presetIndex < MidiPresetPrograms::firstUserProgram)
        row->setTooltip("MIDI Program Change " + String(static_cast<int>(presetIndex)) + " (zero-based)");
    if (target == Tab::favorites)
        setFavoriteAction(*row, String::fromUTF8(preset.id), true);
    row->onClick = [this, presetIndex]
    {
        if (onSelect)
            onSelect(static_cast<int>(presetIndex + 1));
    };
    list.addChildComponent(*row);
    rows[indexOf(target)].push_back(std::move(row));
}

void PresetLibrary::refreshFactoryFavorites()
{
    std::vector<PresetReference> entries;
    (void) favorites.read(entries);
    const auto catalog = studioPresets();
    auto& factoryRows = rows[indexOf(Tab::factory)];
    for (std::size_t i = 0; i < catalog.size(); ++i)
    {
        const PresetReference reference { String::fromUTF8(catalog[i].id) };
        setFavoriteAction(*factoryRows[i], reference, std::ranges::find(entries, reference) != entries.end());
    }
}

void PresetLibrary::refreshRecentPresets()
{
    std::vector<PresetReference> entries;
    const auto result = recentPresets != nullptr ? recentPresets->read(entries) : juce::Result::ok();
    refreshPresetLinks(Tab::recent, entries, result);
}

void PresetLibrary::refreshFavorites()
{
    std::vector<PresetReference> entries;
    const auto result = favorites.read(entries);
    refreshPresetLinks(Tab::favorites, entries, result);
}

void PresetLibrary::refreshPresetLinks(Tab target, std::span<const PresetReference> entries, const juce::Result& result)
{
    const auto tab = indexOf(target);
    auto& updated = rows[tab];
    updated.clear();
    errors[tab] = result.getErrorMessage();

    const auto catalog = studioPresets();
    for (const auto& entry : entries)
    {
        if (const auto* file = std::get_if<juce::File>(&entry))
        {
            if (target == Tab::recent && !file->existsAsFile())
                continue;
            auto details = file->getParentDirectory().getFileName();
            if (target == Tab::recent)
                details = String::fromUTF8("Saved · ") + details;
            auto row = std::make_unique<PresetRow>(userPresets.displayName(*file), details);
            if (target == Tab::favorites)
                setFavoriteAction(*row, entry, true);
            row->setTooltip(target == Tab::favorites && details.isNotEmpty()
                                ? details + "\n" + file->getFullPathName() : file->getFullPathName());
            row->onClick = [this, saved = *file] { if (onRecallFile) onRecallFile(saved); };
            list.addChildComponent(*row);
            updated.push_back(std::move(row));
        }
        else
        {
            const auto& id = std::get<String>(entry);
            const auto preset = std::ranges::find_if(catalog, [&](const auto& candidate) { return id == candidate.id; });
            if (preset != catalog.end())
                addFactoryRow(static_cast<std::size_t>(preset - catalog.begin()), target);
        }
    }
    resized();
    repaint();
}

void PresetLibrary::refreshUserPresets()
{
    std::vector<UserPresets::Entry> files;
    const auto result = userPresets.list(files);
    filters.setEntries(files);
    const auto tab = indexOf(Tab::user);
    auto& updated = rows[tab];
    updated.clear();
    errors[tab] = result.getErrorMessage();

    const SafePointer<PresetLibrary> safe(this);
    for (const auto& entry : files)
    {
        const auto& file = entry.file;
        auto details = entry.metadata.category;
        if (!entry.metadata.tags.isEmpty())
        {
            if (details.isNotEmpty())
                details += String::fromUTF8(" · ");
            details += entry.metadata.tags.joinIntoString(", ");
        }
        auto row = std::make_unique<PresetRow>(entry.name, details, entry.metadata);
        row->setAction(PresetRow::Action::menu, "Actions for " + entry.name, [safe, entry](juce::Component& target)
        {
            if (safe)
                safe->showUserActions(entry, target);
        });
        row->setTooltip(details.isNotEmpty() ? details + "\n" + file.getFullPathName() : file.getFullPathName());
        row->onClick = [this, file] { if (onRecallFile) onRecallFile(file); };
        list.addChildComponent(*row);
        updated.push_back(std::move(row));
    }
    resized();
    repaint();
}

/// Bind the favorite star to the preset reference, with an accessible add or remove label.
void PresetLibrary::setFavoriteAction(PresetRow& row, const PresetReference& entry, bool favorite)
{
    const auto label = favorite ? "Remove " + row.getName() + " from favorites" : "Add " + row.getName() + " to favorites";
    const SafePointer<PresetLibrary> safe(this);
    const auto glyph = favorite ? PresetRow::Action::removeFavorite : PresetRow::Action::addFavorite;
    row.setAction(glyph, label, [safe, entry, favorite](juce::Component&)
    {
        // Refresh after the click so the button can finish dispatching its callback.
        juce::MessageManager::callAsync([safe, entry, favorite]
        {
            if (safe)
                safe->changeFavorite(entry, !favorite);
        });
    });
}

void PresetLibrary::addFavorite(const juce::File& file)
{
    changeFavorite(file, true);
}

void PresetLibrary::changeFavorite(const PresetReference& entry, bool favorite)
{
    if (const auto result = favorites.setFavorite(entry, favorite); result.failed())
    {
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
            "Preset favorites", result.getErrorMessage(), {}, this);
        return;
    }

    if (activeTab == Tab::factory)
        refreshFactoryFavorites();
    else if (activeTab == Tab::favorites)
    {
        if (favorite)
        {
            search.clear();
            scroller.setViewPosition(0, 0);
        }
        refreshFavorites();
        if (!favorite)
            addPreset.grabKeyboardFocus();
    }
}
} // namespace cyfrin::ui
