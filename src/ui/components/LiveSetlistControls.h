#pragma once

#include "features/presets/SetlistLibrary.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <optional>

namespace cyfrin { class Processor; }

namespace cyfrin::ui
{
class LiveSetlistControls final : public juce::Component
{
public:
    explicit LiveSetlistControls(Processor& processor);

    const Setlist* active() const { return state.active(); }
    void refresh();
    void showEntryMenu(std::size_t index, juce::Component& anchor);
    std::function<void(bool resetPosition)> onChange;

private:
    void resized() override;
    juce::Result load(const Setlist* cueEdit = nullptr);
    void commit(const juce::Result& result, const Setlist* cueEdit = nullptr);
    void report(const juce::Result& result);
    void showManageMenu();
    void requestName(std::optional<Setlist> list);
    void confirmDelete(const Setlist& list);
    void chooseSavedPreset(const Setlist& list);
    void append(const Setlist& list, PresetReference entry);
    void editCue(const Setlist& list, std::size_t index);

    Processor& processor;
    SetlistLibrary library;
    SetlistLibrary::State state;
    juce::ComboBox selector;
    juce::TextButton manage { "Manage" };
    std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace cyfrin::ui
