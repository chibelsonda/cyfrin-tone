#pragma once

#include "features/presets/PresetFavorites.h"
#include "features/presets/UserPresets.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace cyfrin::ui
{
class PresetLibrary final : public juce::Component
{
public:
    explicit PresetLibrary(bool showMidiPrograms);
    ~PresetLibrary() override;
    void setCurrent(const juce::String& name);
    void setMidiProgramError(const juce::String& error);
    void addFavorite(const juce::File& file);
    const juce::File& userPresetDirectory() const noexcept { return userPresets.directory(); }
    juce::String presetDisplayName(const juce::File& file) const { return userPresets.displayName(file); }
    void paint(juce::Graphics& graphics) override;
    void resized() override;

    std::function<void(int)> onSelect;
    std::function<void()> onSave;
    std::function<void()> onLoad;
    std::function<void(juce::Component&)> onMidiPrograms;
    std::function<void()> onChooseFavorite;
    std::function<juce::MemoryBlock()> captureRig;
    std::function<void(const juce::File&)> onRecallFile;

private:
    class PresetRow;
    enum class Tab { factory, user, favorites };
    static constexpr auto indexOf(Tab value) noexcept { return static_cast<std::size_t>(value); }
    void showTab(Tab next);
    void refreshFiles(Tab target);
    void changeFavorite(const juce::File& file, bool favorite);
    void showUserActions(const UserPresets::Entry& entry, juce::Component& target);
    void requestName(const juce::String& title, const juce::String& name, const juce::String& action,
                     std::function<juce::Result(const juce::String&)> apply);
    void revealUserPreset(const juce::File& file);
    void revealCurrent();
    void revealRow(const PresetRow& row);

    juce::TextEditor search;
    juce::TextButton save { "Export preset" }, load { "Import preset" };
    juce::TextButton midiPrograms { "MIDI presets" };
    std::array<juce::TextButton, 3> tabs { juce::TextButton { "Factory" }, juce::TextButton { "User" },
                                         juce::TextButton { "Favorites" } };
    juce::TextButton addPreset { juce::String::fromUTF8("Add preset…") };
    juce::TextButton saveUser { juce::String::fromUTF8("Save rig…") }, openFolder { "Folder" };
    juce::Component list;
    juce::Viewport scroller;
    std::array<std::vector<std::unique_ptr<PresetRow>>, 3> rows;
    std::array<juce::String, 3> errors;
    PresetFavorites favorites;
    UserPresets userPresets;
    juce::String currentPreset;
    Tab activeTab = Tab::factory;
    bool emptyResult = false;
};
} // namespace cyfrin::ui
