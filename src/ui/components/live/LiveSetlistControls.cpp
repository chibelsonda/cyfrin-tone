#include "ui/components/live/LiveSetlistControls.h"

#include "apps/plugin/Processor.h"
#include "core/parameters/Preset.h"
#include "features/presets/PresetFiles.h"
#include "features/presets/UserPresets.h"
#include "ui/theme/StudioTheme.h"

#include <utility>

namespace cyfrin::ui
{
namespace
{
constexpr int midiPresetsId = 1;
constexpr int firstSetlistId = 2;
}

LiveSetlistControls::LiveSetlistControls(Processor& owner) : processor(owner)
{
    selector.setTitle("Choose a Live setlist or MIDI presets");
    selector.addItem("MIDI presets", midiPresetsId);
    selector.setSelectedId(midiPresetsId, juce::dontSendNotification);
    selector.onChange = [this]
    {
        const auto index = selector.getSelectedId() - firstSetlistId;
        const auto id = index >= 0 && static_cast<std::size_t>(index) < state.lists.size()
            ? state.lists[static_cast<std::size_t>(index)].id : juce::String {};
        commit(library.select(id));
    };
    manage.setTitle("Manage Live setlists");
    manage.setTooltip("Create a setlist or add presets to the selected setlist");
    manage.onClick = [this] { showManageMenu(); };
    addAndMakeVisible(selector);
    addAndMakeVisible(manage);
}

void LiveSetlistControls::resized()
{
    auto area = getLocalBounds();
    manage.setBounds(area.removeFromRight(64));
    area.removeFromRight(6);
    selector.setBounds(area);
}

void LiveSetlistControls::refresh()
{
    report(load());
}

juce::Result LiveSetlistControls::load(const Setlist* cueEdit)
{
    SetlistLibrary::State updated;
    const auto result = library.read(updated);
    bool changed = false;
    bool resetPosition = true;
    if (result.wasOk())
    {
        const auto* before = active();
        const auto* after = updated.active();
        changed = before == nullptr || after == nullptr ? before != after
            : before->id != after->id || before->entries != after->entries;
        resetPosition = cueEdit == nullptr || before == nullptr || after == nullptr
                        || before->id != after->id || *after != *cueEdit;
        state = std::move(updated);
    }

    selector.clear(juce::dontSendNotification);
    selector.addItem("MIDI presets", midiPresetsId);
    auto selected = midiPresetsId;
    for (std::size_t i = 0; i < state.lists.size(); ++i)
    {
        const auto id = firstSetlistId + static_cast<int>(i);
        selector.addItem(state.lists[i].name, id);
        if (state.lists[i].id == state.activeId)
            selected = id;
    }
    selector.setSelectedId(selected, juce::dontSendNotification);
    if (changed && onChange)
        onChange(resetPosition);
    return result;
}

void LiveSetlistControls::commit(const juce::Result& result, const Setlist* cueEdit)
{
    const auto refreshed = load(result.wasOk() ? cueEdit : nullptr);
    report(result.failed() ? result : refreshed);
}

void LiveSetlistControls::report(const juce::Result& result)
{
    if (result.failed())
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
            "Live setlists", result.getErrorMessage(), {}, this);
}

void LiveSetlistControls::showManageMenu()
{
    juce::PopupMenu menu;
    menu.setLookAndFeel(&getLookAndFeel());
    const SafePointer<LiveSetlistControls> safe(this);
    menu.addItem(juce::String::fromUTF8("New setlist…"), [safe] { if (safe) safe->requestName({}); });
    if (const auto* list = active())
    {
        const auto canAdd = list->entries.size() < SetlistLibrary::maximumEntries;
        juce::PopupMenu factoryMenu;
        for (const auto& preset : studioPresets())
            factoryMenu.addItem(juce::String::fromUTF8(preset.name), [safe, expected = *list, id = juce::String::fromUTF8(preset.id)]
            {
                if (safe)
                    safe->append(expected, id);
            });
        menu.addSubMenu("Add factory preset", factoryMenu, canAdd);
        menu.addItem(juce::String::fromUTF8("Add saved preset…"), canAdd, false, [safe, expected = *list]
        {
            if (safe)
                safe->chooseSavedPreset(expected);
        });
        menu.addSeparator();
        menu.addItem(juce::String::fromUTF8("Rename setlist…"), [safe, expected = *list]
        {
            if (safe)
                safe->requestName(expected);
        });
        menu.addItem(juce::String::fromUTF8("Delete setlist…"), [safe, expected = *list]
        {
            if (safe)
                safe->confirmDelete(expected);
        });
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&manage).withDeletionCheck(*this));
}

void LiveSetlistControls::requestName(std::optional<Setlist> list)
{
    auto* dialog = new StudioAlertWindow(list ? "Rename setlist" : "New setlist", {},
        juce::MessageBoxIconType::NoIcon, this);
    dialog->addTextEditor("name", list ? list->name : juce::String {}, "Setlist name");
    dialog->addButton(list ? "Save" : "Create", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe = SafePointer<LiveSetlistControls>(this), fields = SafePointer<StudioAlertWindow>(dialog),
         expected = std::move(list)](int choice)
        {
            if (!safe || !fields || choice != 1)
                return;
            const auto name = fields->getTextEditorContents("name");
            if (expected)
            {
                auto updated = *expected;
                updated.name = name;
                safe->commit(safe->library.update(*expected, std::move(updated)));
            }
            else
                safe->commit(safe->library.create(name));
        }), true);
    if (auto* field = dialog->getTextEditor("name"))
    {
        field->grabKeyboardFocus();
        field->selectAll();
    }
}

void LiveSetlistControls::confirmDelete(const Setlist& list)
{
    juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::WarningIcon, "Delete setlist",
        "Delete “" + list.name + "” from Live?", "Delete", "Cancel", this,
        juce::ModalCallbackFunction::create([safe = SafePointer<LiveSetlistControls>(this), expected = list](int choice)
        {
            if (safe && choice == 1)
                safe->commit(safe->library.remove(expected));
        }));
}

void LiveSetlistControls::chooseSavedPreset(const Setlist& list)
{
    auto folder = UserPresets().directory();
    if (!folder.isDirectory())
        folder = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    chooser = std::make_unique<juce::FileChooser>("Add a saved preset", folder, rigPresetFileFilter(), true, false, this);
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = SafePointer<LiveSetlistControls>(this), expected = list](const juce::FileChooser& dialog)
        {
            const auto file = dialog.getResult();
            if (!safe || file == juce::File {})
                return;
            if (safe->processor.validatePresetFile(file))
                safe->append(expected, file);
            else
                safe->report(juce::Result::fail("Choose a readable Cyfrin Tone rig preset."));
        });
}

void LiveSetlistControls::append(const Setlist& list, PresetReference entry)
{
    auto updated = list;
    updated.entries.push_back({ std::move(entry), {}, {} });
    commit(library.update(list, std::move(updated)));
}

void LiveSetlistControls::editCue(const Setlist& list, std::size_t index)
{
    const auto& cue = list.entries[index];
    auto* dialog = new StudioAlertWindow("Edit song and section", {}, juce::MessageBoxIconType::NoIcon, this);
    dialog->addTextEditor("song", cue.song, "Song");
    dialog->addTextEditor("section", cue.section, "Section");
    dialog->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe = SafePointer<LiveSetlistControls>(this), fields = SafePointer<StudioAlertWindow>(dialog), expected = list, index](int choice)
        {
            if (!safe || !fields || choice != 1)
                return;
            auto updated = expected;
            auto& entry = updated.entries[index];
            entry.song = fields->getTextEditorContents("song").trim();
            entry.section = fields->getTextEditorContents("section").trim();
            safe->commit(safe->library.update(expected, updated), &updated);
        }), true);
    if (auto* field = dialog->getTextEditor("song"))
    {
        field->grabKeyboardFocus();
        field->selectAll();
    }
}

void LiveSetlistControls::showEntryMenu(std::size_t index, juce::Component& anchor)
{
    const auto* list = active();
    if (list == nullptr || index >= list->entries.size())
        return;

    enum { edit = 1, moveUp, moveDown, remove };
    juce::PopupMenu menu;
    menu.setLookAndFeel(&getLookAndFeel());
    menu.addItem(edit, juce::String::fromUTF8("Edit song and section…"));
    menu.addSeparator();
    menu.addItem(moveUp, "Move up", index > 0);
    menu.addItem(moveDown, "Move down", index + 1 < list->entries.size());
    menu.addItem(remove, "Remove from setlist");
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&anchor).withDeletionCheck(*this),
        [safe = SafePointer<LiveSetlistControls>(this), expected = *list, index](int choice)
        {
            if (!safe || choice == 0)
                return;
            if (choice == edit)
            {
                safe->editCue(expected, index);
                return;
            }
            auto updated = expected;
            if (choice == remove)
                updated.entries.erase(updated.entries.begin() + static_cast<std::ptrdiff_t>(index));
            else
                std::swap(updated.entries[index], updated.entries[choice == moveUp ? index - 1 : index + 1]);
            safe->commit(safe->library.update(expected, std::move(updated)));
        });
}
} // namespace cyfrin::ui
