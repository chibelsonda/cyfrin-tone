#pragma once

#include "features/presets/PresetFavorites.h"
#include "features/presets/RecentPresets.h"
#include "features/presets/UserPresets.h"
#include "ui/components/PresetFilters.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>
#include <memory>
#include <span>
#include <vector>

namespace cyfrin::ui
{
class PresetRow;

class PresetLibrary final : public juce::Component
{
public:
    PresetLibrary(const RecentPresets* history, std::function<juce::PopupMenu()> midiProgramsMenu);
    ~PresetLibrary() override;
    void setCurrent(const juce::String& name);
    void setMidiProgramError(const juce::String& error);
    void addFavorite(const juce::File& file);
    void updateRecentPresets(unsigned revision);
    const juce::File& userPresetDirectory() const noexcept { return userPresets.directory(); }
    juce::String presetDisplayName(const juce::File& file) const { return userPresets.displayName(file); }
    void paint(juce::Graphics& graphics) override;
    void resized() override;

    std::function<void(int)> onSelect;
    std::function<void()> onSave;
    std::function<void()> onLoad;
    std::function<void()> onChooseFavorite;
    std::function<juce::MemoryBlock()> captureRig;
    std::function<void(const juce::File&)> onRecallFile;

private:
    enum class Tab { factory, user, favorites, recent, count };
    static constexpr auto tabCount = static_cast<std::size_t>(Tab::count);
    static constexpr int allArtists = 1;
    static constexpr auto indexOf(Tab value) noexcept { return static_cast<std::size_t>(value); }
    void showTab(Tab next);
    void refreshUserPresets();
    void configureArtistFilter();
    void refreshFavorites();
    void refreshRecentPresets();
    void refreshPresetLinks(Tab target, std::span<const PresetReference> entries, const juce::Result& result);
    void addFactoryRow(std::size_t presetIndex, Tab target);
    void refreshFactoryFavorites();
    void setFavoriteAction(PresetRow& row, const PresetReference& entry, bool favorite);
    void changeFavorite(const PresetReference& entry, bool favorite);
    void showPresetActions();
    void showUserActions(const UserPresets::Entry& entry, juce::Component& target);
    void editMetadata(const UserPresets::Entry& entry);
    void requestName(const juce::String& title, const juce::String& name, const juce::String& action,
                     std::function<juce::Result(const juce::String&)> apply);
    void revealUserPreset(const juce::File& file);
    void revealCurrent();
    void revealRow(const PresetRow& row);

    juce::TextEditor search;
    PresetFilters filters;
    juce::ComboBox artistFilter;
    juce::Label artistLabel;
    juce::TextButton presetActions { juce::String::fromUTF8("⋯") };
    std::array<juce::TextButton, tabCount> tabs { juce::TextButton { "Factory" }, juce::TextButton { "User" },
                                                juce::TextButton { "Favorites" }, juce::TextButton { "Recent" } };
    juce::TextButton addPreset { juce::String::fromUTF8("Add preset…") };
    juce::TextButton saveUser { juce::String::fromUTF8("Save rig…") }, openFolder { "Folder" };
    juce::Component list;
    juce::Viewport scroller;
    std::array<std::vector<std::unique_ptr<PresetRow>>, tabCount> rows;
    std::array<juce::String, tabCount> errors;
    PresetFavorites favorites;
    UserPresets userPresets;
    const RecentPresets* recentPresets;
    const std::function<juce::PopupMenu()> createMidiProgramsMenu;
    unsigned recentRevision = 0;
    juce::String currentPreset;
    Tab activeTab = Tab::factory;
    bool emptyResult = false;
};
} // namespace cyfrin::ui
