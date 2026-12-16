#include "ui/components/live/LiveView.h"

#include "apps/plugin/Processor.h"
#include "features/midi/MidiPresetPrograms.h"
#include "features/presets/UserPresets.h"
#include "ui/components/live/LivePerformanceButton.h"
#include "ui/theme/StudioTheme.h"

#include <algorithm>
#include <utility>

namespace cyfrin::ui
{
namespace
{
juce::String cueText(const juce::String& first, const juce::String& second)
{
    if (first.isEmpty())
        return second;
    if (second.isEmpty())
        return first;
    return first + juce::String::fromUTF8(" · ") + second;
}

std::optional<std::size_t> factoryIndex(const juce::String& id)
{
    const auto catalog = studioPresets();
    const auto found = std::ranges::find_if(catalog, [&](const auto& preset) { return id == preset.id; });
    if (found == catalog.end())
        return {};
    return static_cast<std::size_t>(found - catalog.begin());
}
} // namespace

void LiveView::appendPreset(int program, juce::String title, juce::String description)
{
    const auto index = static_cast<int>(presets.size());
    auto button = std::make_unique<LivePerformanceButton>(true);
    button->onClick = [this, program, index]
    {
        if (program >= 0)
            recallPreset(program);
        else
            recallSetlistPreset(index);
    };
    if (program < 0)
        button->addEditAction("Edit setlist entry " + juce::String(index + 1), [this, index](juce::Component& anchor)
        {
            setlists.showEntryMenu(static_cast<std::size_t>(index), anchor);
        });
    presetList.addAndMakeVisible(*button);
    presets.push_back({ program, std::move(title), std::move(description), std::move(button) });
}

void LiveView::rebuildPresets()
{
    presets.clear();
    selectedProgram = -1;
    const auto catalog = studioPresets();
    if (const auto* setlist = setlists.active())
    {
        const UserPresets managed;
        for (const auto& entry : setlist->entries)
        {
            juce::String title, source;
            bool available = false;
            if (const auto* file = std::get_if<juce::File>(&entry.preset))
            {
                available = file->existsAsFile();
                title = managed.displayName(*file);
                source = available ? "Saved preset" : "File missing";
            }
            else
            {
                const auto& id = std::get<juce::String>(entry.preset);
                const auto index = factoryIndex(id);
                available = index.has_value();
                title = index ? juce::String::fromUTF8(catalog[*index].name) : id;
                source = available ? "Factory preset" : "Factory preset unavailable";
            }
            const auto cue = cueText(entry.section, entry.song);
            const auto description = available && cue.isNotEmpty() ? cue : cueText(source, cue);
            appendPreset(-1, std::move(title), cueText(juce::String(presets.size() + 1), description));
        }
    }
    else
    {
        for (int program = 0; program < MidiPresetPrograms::firstUserProgram && program < static_cast<int>(catalog.size()); ++program)
            appendPreset(program, juce::String::fromUTF8(catalog[static_cast<std::size_t>(program)].name),
                juce::String::fromUTF8("Factory · MIDI ") + juce::String(program));
        const auto& assigned = *processor.standaloneMidiPresets();
        for (int program = MidiPresetPrograms::firstUserProgram; program < MidiPresetPrograms::programCount; ++program)
            if (const auto file = assigned.file(program); file != juce::File {})
                appendPreset(program, file.getFileNameWithoutExtension(), juce::String::fromUTF8("Saved · MIDI ") + juce::String(program));
    }
    layoutPresets();
}

void LiveView::recallPreset(int program)
{
    processor.recallMidiPreset(program);
    refresh(processor.routingState().chain);
}

void LiveView::recallSetlistPreset(int position)
{
    const auto* setlist = setlists.active();
    if (setlist == nullptr || !juce::isPositiveAndBelow(position, static_cast<int>(setlist->entries.size())))
        return;
    const auto index = static_cast<std::size_t>(position);
    const auto& entry = setlist->entries[index].preset;
    const auto recall = [&]
    {
        if (const auto* file = std::get_if<juce::File>(&entry))
            return processor.importPresetFile(*file);
        const auto factory = factoryIndex(std::get<juce::String>(entry));
        return factory.has_value() && processor.selectFactoryPreset(*factory);
    };

    if (recall())
    {
        setlistPosition = position;
        setlistNotice.clear();
        revealPreset(*presets[index].button);
    }
    else
        setlistNotice = "Could not open " + presets[index].title + ".";
    refresh(processor.routingState().chain);
}

void LiveView::stepPreset(int direction)
{
    if (setlists.active() != nullptr)
    {
        recallSetlistPreset(setlistPosition + direction);
        return;
    }
    if (const auto program = adjacentProgram(direction))
        recallPreset(*program);
}

std::optional<int> LiveView::adjacentProgram(int direction) const
{
    if (presets.empty())
        return {};
    const auto current = std::ranges::find(presets, selectedProgram, &PresetButton::program);
    const auto count = static_cast<int>(presets.size());
    const auto position = current == presets.end() ? (direction > 0 ? -1 : 0) : static_cast<int>(current - presets.begin());
    return presets[static_cast<std::size_t>((position + direction + count) % count)].program;
}

/** @brief Refresh the active list and follow its real Next cue for speculative asset preparation. */
void LiveView::refreshPresets()
{
    if (const auto* setlist = setlists.active())
    {
        const auto reference = processor.activePresetReference();
        const auto count = static_cast<int>(presets.size());
        const auto positionIsValid = juce::isPositiveAndBelow(setlistPosition, count);
        const auto* entry = positionIsValid ? &setlist->entries[static_cast<std::size_t>(setlistPosition)] : nullptr;
        const auto active = entry != nullptr && reference && entry->preset == *reference;
        const auto cue = active ? cueText(entry->song, entry->section) : juce::String {};
        currentCue.setText(cue.isNotEmpty() ? cue : "Current preset", juce::dontSendNotification);
        currentCue.setTooltip(cue);
        const auto hasNext = juce::isPositiveAndBelow(setlistPosition + 1, count);
        refreshNavigationButtons(setlistPosition > 0, hasNext, hasNext
            ? std::optional<PresetReference>(setlist->entries[static_cast<std::size_t>(setlistPosition + 1)].preset) : std::nullopt);
        for (std::size_t i = 0; i < presets.size(); ++i)
        {
            const auto& choice = presets[i];
            choice.button->update(choice.title, choice.description, active && static_cast<int>(i) == setlistPosition,
                                  choice.description);
        }
        return;
    }

    currentCue.setText("Current preset", juce::dontSendNotification);
    currentCue.setTooltip({});
    auto program = processor.activePresetProgram();
    if (program < 0)
    {
        const auto name = processor.presetName();
        const auto factory = std::ranges::find_if(presets, [&name](const PresetButton& choice)
        {
            return choice.program < MidiPresetPrograms::firstUserProgram && choice.title == name;
        });
        if (factory != presets.end())
            program = factory->program;
    }
    for (auto& choice : presets)
    {
        const auto active = choice.program == program;
        choice.button->update(choice.title, choice.description, active);
        if (active && selectedProgram != program)
            revealPreset(*choice.button);
    }
    selectedProgram = program;
    std::optional<PresetReference> upcoming;
    if (const auto upcomingProgram = adjacentProgram(1))
    {
        if (*upcomingProgram < MidiPresetPrograms::firstUserProgram)
            upcoming = juce::String::fromUTF8(studioPresets()[static_cast<std::size_t>(*upcomingProgram)].id);
        else if (const auto file = processor.standaloneMidiPresets()->file(*upcomingProgram); file != juce::File())
            upcoming = file;
    }
    refreshNavigationButtons(!presets.empty(), !presets.empty(), std::move(upcoming));
}

void LiveView::refreshNavigationButtons(bool canGoBack, bool canGoForward, std::optional<PresetReference> upcoming)
{
    processor.preloadLivePreset(upcoming);
    nextAssets.setVisible(upcoming && processor.livePresetPreloaded(*upcoming));
    const auto& switches = *processor.standaloneMidiSwitches();
    const auto update = [&switches](MidiMenuButton& button, bool available, MidiSwitches::Target target)
    {
        const auto colour = available ? foreground : muted;
        if (!button.isColourSpecified(juce::TextButton::textColourOffId) || button.findColour(juce::TextButton::textColourOffId) != colour)
            button.setColour(juce::TextButton::textColourOffId, colour);
        const auto binding = switches.binding(target);
        auto hint = button.getTitle();
        if (binding.kind != MidiSwitches::Kind::none)
            hint += " · " + midiBindingText(binding);
        button.setTooltip(hint + "\nRight-click or Shift+F10 for MIDI Learn");
    };
    update(previous, canGoBack, MidiSwitches::Target::livePrevious);
    update(next, canGoForward, MidiSwitches::Target::liveNext);
}

void LiveView::layoutPresets()
{
    constexpr int height = 52;
    const auto listHeight = static_cast<int>(presets.size()) * height;
    const auto scrollWidth = listHeight > presetScroll.getHeight() ? presetScroll.getScrollBarThickness() : 0;
    const auto width = std::max(0, presetScroll.getWidth() - scrollWidth);
    presetList.setSize(width, listHeight);
    for (std::size_t i = 0; i < presets.size(); ++i)
        presets[i].button->setBounds(0, static_cast<int>(i) * height, width, height - 5);

    if (setlists.active() != nullptr)
    {
        if (juce::isPositiveAndBelow(setlistPosition, static_cast<int>(presets.size())))
            revealPreset(*presets[static_cast<std::size_t>(setlistPosition)].button);
    }
    else if (const auto selected = std::ranges::find(presets, selectedProgram, &PresetButton::program); selected != presets.end())
        revealPreset(*selected->button);
}

void LiveView::revealPreset(const juce::Component& item)
{
    const auto top = presetScroll.getViewPositionY();
    if (item.getY() < top)
        presetScroll.setViewPosition(0, item.getY());
    else if (item.getBottom() > top + presetScroll.getViewHeight())
        presetScroll.setViewPosition(0, item.getBottom() - presetScroll.getViewHeight());
}
} // namespace cyfrin::ui
