#include "ui/components/presets/PresetLibrary.h"

#include "ui/theme/StudioTheme.h"

#include <utility>

namespace cyfrin::ui
{
void PresetLibrary::showPresetActions()
{
    juce::PopupMenu menu;
    menu.setLookAndFeel(&getLookAndFeel());
    const SafePointer<PresetLibrary> safe(this);
    menu.addItem(String::fromUTF8("Import preset…"), [safe]
    {
        if (safe && safe->onLoad)
            safe->onLoad();
    });
    menu.addItem(String::fromUTF8("Export preset…"), [safe]
    {
        if (safe && safe->onSave)
            safe->onSave();
    });
    if (createMidiProgramsMenu)
    {
        menu.addSeparator();
        menu.addSubMenu("MIDI preset assignments", createMidiProgramsMenu());
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&presetActions).withDeletionCheck(*this));
}

void PresetLibrary::showUserActions(const UserPresets::Entry& entry, juce::Component& target)
{
    juce::PopupMenu menu;
    menu.setLookAndFeel(&getLookAndFeel());
    const SafePointer<PresetLibrary> safe(this);
    menu.addItem("Rename", [safe, entry]
    {
        if (safe)
            safe->requestName("Rename user preset", entry.name, "Rename", [safe, file = entry.file](const String& name)
            {
                const auto result = safe->userPresets.rename(file, name);
                if (result.wasOk())
                    safe->revealUserPreset(file);
                return result;
            });
    });
    menu.addItem("Duplicate", [safe, entry]
    {
        if (safe)
            safe->requestName("Duplicate user preset", "Copy of " + entry.name, "Duplicate", [safe, file = entry.file](const String& name)
            {
                juce::File saved;
                const auto result = safe->userPresets.duplicate(file, name, saved);
                if (result.wasOk())
                    safe->revealUserPreset(saved);
                return result;
            });
    });
    menu.addItem(String::fromUTF8("Category and tags…"), [safe, entry]
    {
        if (safe)
            safe->editMetadata(entry);
    });
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&target).withDeletionCheck(*this));
}

void PresetLibrary::requestName(const String& title, const String& name, const String& action,
                                std::function<juce::Result(const String&)> apply)
{
    auto* prompt = new StudioAlertWindow(title, {}, juce::MessageBoxIconType::NoIcon, this);
    addTextInput(*prompt, "name", name, "Preset name");
    prompt->addButton(action, 1, juce::KeyPress(juce::KeyPress::returnKey));
    prompt->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    prompt->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe = SafePointer<PresetLibrary>(this), dialog = SafePointer<juce::AlertWindow>(prompt), apply = std::move(apply)](int choice)
        {
            if (!safe || !dialog || choice != 1)
                return;
            if (const auto result = apply(dialog->getTextEditorContents("name")); result.failed())
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                    "Unable to update preset", result.getErrorMessage(), {}, safe.getComponent());
        }), true);
    if (auto* editor = prompt->getTextEditor("name"))
    {
        editor->grabKeyboardFocus();
        editor->selectAll();
    }
}

void PresetLibrary::editMetadata(const UserPresets::Entry& entry)
{
    auto* dialog = new StudioAlertWindow("Edit preset details", entry.name, juce::MessageBoxIconType::NoIcon, this);
    addTextInput(*dialog, "category", entry.metadata.category, "Category");
    addTextInput(*dialog, "tags", entry.metadata.tags.joinIntoString(", "), "Tags (comma separated)");
    dialog->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe = SafePointer<PresetLibrary>(this), fields = SafePointer<juce::AlertWindow>(dialog), file = entry.file](int choice)
        {
            if (!safe || !fields || choice != 1)
                return;
            const auto result = safe->userPresets.classify(file, fields->getTextEditorContents("category"),
                                                          fields->getTextEditorContents("tags"));
            if (result.wasOk())
                safe->refreshUserPresets();
            else
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                    "Unable to update preset details", result.getErrorMessage(), {}, safe.getComponent());
        }), true);
    if (auto* categoryEditor = dialog->getTextEditor("category"))
    {
        categoryEditor->grabKeyboardFocus();
        categoryEditor->selectAll();
    }
}
} // namespace cyfrin::ui
