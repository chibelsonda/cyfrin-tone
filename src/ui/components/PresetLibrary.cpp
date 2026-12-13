#include "ui/components/PresetLibrary.h"

#include "core/parameters/Preset.h"
#include "features/midi/MidiPresetPrograms.h"
#include "ui/theme/StudioTheme.h"

#include <algorithm>
#include <utility>

namespace cyfrin::ui
{
class PresetLibrary::PresetRow final : public juce::Button
{
public:
    PresetRow(String name, String description)
        : Button(std::move(name)), description(std::move(description))
    {
        setTitle(getName() + " preset");
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    const String& subtitle() const noexcept { return description; }

    void setAction(String icon, const String& label, std::function<void(juce::Component&)> invoke, bool highlighted = false)
    {
        action.setButtonText(std::move(icon));
        action.setTitle(label);
        action.setTooltip(label);
        if (highlighted)
            action.setColour(juce::TextButton::textColourOffId, accent);
        action.onClick = [this, invoke = std::move(invoke)] { invoke(action); };
        addAndMakeVisible(action);
    }

    void resized() override
    {
        if (action.isVisible())
            action.setBounds(getWidth() - 28, (getHeight() - 24) / 2, 24, 24);
    }

    void paintButton(Graphics& graphics, bool hovered, bool down) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const auto selected = getToggleState();
        if (selected || hovered || down)
        {
            graphics.setColour(selected ? amberDark : raised);
            graphics.fillRoundedRectangle(bounds, controlRadius);
        }
        if (hasKeyboardFocus(true))
            drawOutline(graphics, bounds, controlRadius, accent, focusThickness);
        if (selected)
        {
            graphics.setColour(accent);
            const Rectangle<float> marker(7.0f, bounds.getCentreY() - 8.0f, 2.0f, 16.0f);
            graphics.fillRoundedRectangle(marker, 1.0f);
        }

        auto text = getLocalBounds().reduced(15, 3);
        if (action.isVisible())
            text.removeFromRight(18);
        const auto title = description.isEmpty() ? text : text.removeFromTop(17);
        drawText(graphics, getName(), title, 13, foreground,
                 juce::Justification::centredLeft, true);
        drawText(graphics, description, text, 11, secondary);
    }

private:
    String description;
    juce::TextButton action;
};

PresetLibrary::PresetLibrary(bool showMidiPrograms)
{
    load.setTitle("Import a saved preset");
    load.onClick = [this] { if (onLoad) onLoad(); };
    addAndMakeVisible(load);
    save.setTitle("Export the current preset");
    save.onClick = [this] { if (onSave) onSave(); };
    addAndMakeVisible(save);
    if (showMidiPrograms)
    {
        setMidiProgramError({});
        midiPrograms.onClick = [this] { if (onMidiPrograms) onMidiPrograms(midiPrograms); };
        addAndMakeVisible(midiPrograms);
    }

    search.setTitle("Search presets");
    search.setTextToShowWhenEmpty("Search presets", muted);
    search.setFont(font(13.0f));
    search.setIndents(9, 6);
    search.onTextChange = [this]
    {
        scroller.setViewPosition(0, 0);
        resized();
        repaint();
    };
    addAndMakeVisible(search);

    for (std::size_t i = 0; i < tabs.size(); ++i)
    {
        tabs[i].setToggleState(i == indexOf(activeTab), juce::dontSendNotification);
        tabs[i].onClick = [this, i] { showTab(static_cast<Tab>(i)); };
        addAndMakeVisible(tabs[i]);
    }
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
    {
        auto row = std::make_unique<PresetRow>(String::fromUTF8(presets[i].name), String::fromUTF8(presets[i].category));
        if (showMidiPrograms && i < MidiPresetPrograms::firstUserProgram)
            row->setTooltip("MIDI Program Change " + String(static_cast<int>(i)) + " (zero-based)");
        row->onClick = [this, i]
        {
            if (onSelect)
                onSelect(static_cast<int>(i + 1));
        };
        list.addAndMakeVisible(*row);
        rows[indexOf(Tab::factory)].push_back(std::move(row));
    }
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
    scroller.setViewPosition(0, 0);
    if (next != Tab::factory)
        refreshFiles(next);
    else
    {
        resized();
        repaint();
    }
}

void PresetLibrary::refreshFiles(Tab target)
{
    std::vector<UserPresets::Entry> files;
    const auto bookmarked = target == Tab::favorites;
    const auto readFiles = [&]() -> juce::Result
    {
        if (!bookmarked)
            return userPresets.list(files);
        std::vector<juce::File> bookmarks;
        const auto result = favorites.read(bookmarks);
        for (const auto& file : bookmarks)
            files.push_back({ file, userPresets.displayName(file) });
        return result;
    };
    const auto result = readFiles();
    const auto index = indexOf(target);
    errors[index] = result.getErrorMessage();
    auto& updated = rows[index];
    updated.clear();
    const SafePointer<PresetLibrary> safe(this);
    for (const auto& entry : files)
    {
        const auto& file = entry.file;
        auto row = std::make_unique<PresetRow>(entry.name, bookmarked ? file.getParentDirectory().getFileName() : String {});
        if (bookmarked)
            row->setAction(String::fromUTF8("★"), "Remove " + entry.name + " from favorites", [safe, file](juce::Component&)
            {
                // Rebuilding the list would destroy the button that is delivering this click.
                juce::MessageManager::callAsync([safe, file]
                {
                    if (safe)
                        safe->changeFavorite(file, false);
                });
            }, true);
        else
            row->setAction(String::fromUTF8("…"), "Actions for " + entry.name, [safe, entry](juce::Component& targetButton)
            {
                if (safe)
                    safe->showUserActions(entry, targetButton);
            });
        row->setTooltip(file.getFullPathName());
        row->onClick = [this, file] { if (onRecallFile) onRecallFile(file); };
        list.addChildComponent(*row);
        updated.push_back(std::move(row));
    }
    resized();
    repaint();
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
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&target).withDeletionCheck(*this));
}

void PresetLibrary::requestName(const String& title, const String& name, const String& action,
                                std::function<juce::Result(const String&)> apply)
{
    auto* prompt = new juce::AlertWindow(title, {}, juce::MessageBoxIconType::NoIcon, this);
    prompt->addTextEditor("name", name, "Preset name");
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

void PresetLibrary::revealUserPreset(const juce::File& file)
{
    search.clear();
    showTab(Tab::user);
    const auto name = userPresets.displayName(file);
    for (const auto& row : rows[indexOf(Tab::user)])
        if (row->getName() == name)
        {
            revealRow(*row);
            row->grabKeyboardFocus();
            break;
        }
}

void PresetLibrary::addFavorite(const juce::File& file)
{
    changeFavorite(file, true);
}

void PresetLibrary::changeFavorite(const juce::File& file, bool favorite)
{
    if (const auto result = favorites.setFavorite(file, favorite); result.failed())
    {
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
            "Preset favorites", result.getErrorMessage(), {}, this);
        return;
    }
    if (favorite)
    {
        search.clear();
        scroller.setViewPosition(0, 0);
    }
    refreshFiles(Tab::favorites);
    if (!favorite && activeTab == Tab::favorites)
        addPreset.grabKeyboardFocus();
}

void PresetLibrary::setMidiProgramError(const String& error)
{
    const auto tooltip = error.isEmpty() ? String("Manage MIDI Program Change assignments for saved presets") : error;
    if (midiPrograms.getTooltip() == tooltip)
        return;
    midiPrograms.setButtonText(error.isEmpty() ? "MIDI presets" : "MIDI recall failed");
    midiPrograms.setTooltip(tooltip);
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

void PresetLibrary::paint(Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds());
    auto body = getLocalBounds().reduced(12, 8);
    drawText(graphics, "Presets", body.removeFromTop(30), 19, foreground,
             juce::Justification::centredLeft, true);
    drawDivider(graphics, 9.0f, static_cast<float>(getWidth()) - 9.0f, static_cast<float>(search.getY()) - 7.0f);
    if (emptyResult)
    {
        const auto index = indexOf(activeTab);
        constexpr std::array emptyLabels { "No matching presets", "No saved user presets", "No favorites yet" };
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
    body.removeFromTop(35);
    load.setBounds(body.removeFromTop(28));
    body.removeFromTop(4);
    save.setBounds(body.removeFromTop(28));
    if (midiPrograms.isVisible())
    {
        body.removeFromTop(4);
        midiPrograms.setBounds(body.removeFromTop(28));
    }
    body.removeFromTop(15);
    search.setBounds(body.removeFromTop(30));
    body.removeFromTop(6);
    auto tabBar = body.removeFromTop(22);
    constexpr int tabGap = 4;
    const auto tabWidth = tabBar.getWidth() - 2 * tabGap;
    const auto userWidth = tabWidth / 4;
    const auto factoryWidth = (tabWidth - userWidth) / 2 - tabGap;
    tabs[indexOf(Tab::factory)].setBounds(tabBar.removeFromLeft(factoryWidth));
    tabBar.removeFromLeft(tabGap);
    tabs[indexOf(Tab::user)].setBounds(tabBar.removeFromLeft(userWidth));
    tabBar.removeFromLeft(tabGap);
    tabs[indexOf(Tab::favorites)].setBounds(tabBar);
    if (activeTab == Tab::favorites)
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
    }
    body.removeFromTop(4);
    const auto query = search.getText().trim();
    constexpr auto rowHeight = 36;
    int contentsHeight = 0;
    const auto& activeRows = rows[indexOf(activeTab)];
    for (const auto& group : rows)
        if (&group != &activeRows)
            for (const auto& row : group)
                row->setVisible(false);
    for (const auto& row : activeRows)
    {
        const auto matches = query.isEmpty() || row->getName().containsIgnoreCase(query)
                                            || row->subtitle().containsIgnoreCase(query);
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
