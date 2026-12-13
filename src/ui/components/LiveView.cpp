#include "ui/components/LiveView.h"

#include "apps/plugin/Processor.h"
#include "features/midi/MidiPresetPrograms.h"
#include "features/practice/PracticeSession.h"
#include "ui/controls/MidiSwitchMenu.h"
#include "ui/hardware/StudioDevices.h"
#include "ui/theme/StudioTheme.h"

#include <algorithm>

namespace cyfrin::ui
{
namespace
{
constexpr int gap = 10;
constexpr int scrollBarWidth = 7;
const Colour muteBackground(0xff512b2d), muteText(0xfff5bbad);

void reveal(juce::Viewport& scroll, const juce::Component& item)
{
    const auto top = scroll.getViewPositionY();
    if (item.getY() < top)
        scroll.setViewPosition(0, item.getY());
    else if (item.getBottom() > top + scroll.getViewHeight())
        scroll.setViewPosition(0, item.getBottom() - scroll.getViewHeight());
}
} // namespace

class LiveView::PerformanceButton final : public MidiMenuButton
{
public:
    explicit PerformanceButton(bool isPreset = false) : preset(isPreset) {}

    void update(const String& title, const String& description, bool active, String details = {})
    {
        if (getButtonText() == title && subtitle == description && getToggleState() == active && getTooltip() == details)
            return;
        setButtonText(title);
        subtitle = description;
        setTitle(title + ", " + description);
        setToggleState(active, juce::dontSendNotification);
        setTooltip(std::move(details));
        repaint();
    }

    void paintButton(Graphics& graphics, bool highlighted, bool down) override
    {
        const auto active = getToggleState();
        getLookAndFeel().drawButtonBackground(graphics, *this, active ? amberDark : raised, highlighted, down);
        if (active)
            drawOutline(graphics, getLocalBounds().toFloat(), controlRadius, accent);

        auto label = getLocalBounds().reduced(15, 0).withSizeKeepingCentre(getWidth() - 30, preset ? 43 : 51);
        const auto statusColour = active ? accent : secondary;
        drawText(graphics, getButtonText(), label.removeFromTop(preset ? 25 : 31), preset ? 17.0f : 21.0f,
                 foreground, juce::Justification::centredLeft, true);
        if (!preset)
        {
            const auto indicator = label.removeFromLeft(16).withSizeKeepingCentre(8, 8).toFloat();
            graphics.setColour(active ? green : muted);
            graphics.fillEllipse(indicator);
        }
        drawText(graphics, subtitle, label, preset ? 11.0f : 13.0f, statusColour);
    }

private:
    const bool preset;
    String subtitle;
};

struct LiveView::PresetButton
{
    int program;
    String title, description;
    std::unique_ptr<PerformanceButton> button;
};

struct LiveView::Footswitch
{
    Slot slot;
    std::unique_ptr<PerformanceButton> button;
};

LiveView::LiveView(Processor& owner) : processor(owner), tuner(owner.standalonePractice()->tuner()), aby(owner)
{
    presetName.setFont(font(32.0f, true));
    presetName.setMinimumHorizontalScale(0.68f);
    presetName.setColour(juce::Label::textColourId, foreground);
    presetName.setTitle("Current preset");
    tempo.setFont(font(18.0f, true));
    tempo.setColour(juce::Label::textColourId, foreground);
    tempo.setJustificationType(juce::Justification::centred);
    tempo.setTitle("Current tempo");
    notice.setFont(font(13.0f));
    notice.setColour(juce::Label::textColourId, muteText);
    previous.setTitle("Previous Live preset");
    next.setTitle("Next Live preset");
    previous.onClick = [this] { stepPreset(-1); };
    next.onClick = [this] { stepPreset(1); };
    tap.setTooltip("Tap twice at the beat to set the tempo");
    tap.onClick = [this] { processor.tapLocalTempo(juce::Time::getMillisecondCounterHiRes()); };
    tunerButton.setClickingTogglesState(true);
    tunerButton.setTitle("Show chromatic tuner");
    tunerButton.onClick = [this]
    {
        tuner.setVisible(tunerButton.getToggleState());
        tuner.refresh();
        resized();
    };
    mute.setColour(juce::TextButton::buttonOnColourId, muteBackground);
    mute.setColour(juce::TextButton::textColourOnId, muteText);
    mute.onClick = [this]
    {
        processor.setMonitorMuted(!processor.monitorMuted());
        refresh(processor.routingState().chain);
    };

    for (auto* child : std::array<juce::Component*, 10> { &presetName, &tempo, &notice, &previous, &next, &tap,
                                                         &tunerButton, &mute, &presetScroll, &switchScroll })
        addAndMakeVisible(*child);
    addChildComponent(tuner);
    addChildComponent(aby);
    presetScroll.setViewedComponent(&presetList, false);
    switchScroll.setViewedComponent(&switchGrid, false);
    for (auto* scroll : { &presetScroll, &switchScroll })
    {
        scroll->setScrollBarsShown(true, false);
        scroll->setScrollBarThickness(scrollBarWidth);
    }
}

LiveView::~LiveView() = default;

void LiveView::visibilityChanged()
{
    tuner.refresh();
    if (isShowing())
    {
        rebuildPresets();
        refresh(processor.routingState().chain);
    }
}

void LiveView::rebuildPresets()
{
    presets.clear();
    selectedProgram = -1;
    const auto addPreset = [this](int program, String title, String description)
    {
        auto button = std::make_unique<PerformanceButton>(true);
        button->onClick = [this, program] { recallPreset(program); };
        presetList.addAndMakeVisible(*button);
        presets.push_back({ program, std::move(title), std::move(description), std::move(button) });
    };
    const auto factory = studioPresets();
    for (int program = 0; program < MidiPresetPrograms::firstUserProgram && program < static_cast<int>(factory.size()); ++program)
        addPreset(program, String::fromUTF8(factory[static_cast<std::size_t>(program)].name), String::fromUTF8("Factory · MIDI ") + String(program));
    const auto& assigned = *processor.standaloneMidiPresets();
    for (int program = MidiPresetPrograms::firstUserProgram; program < MidiPresetPrograms::programCount; ++program)
        if (const auto file = assigned.file(program); file != juce::File {})
            addPreset(program, file.getFileNameWithoutExtension(), String::fromUTF8("Saved · MIDI ") + String(program));
    layoutLists();
}

void LiveView::rebuildFootswitches(const RackChain& chain)
{
    displayedChain = chain;
    aby.setVisible(chain.parallel.active());
    footswitches.clear();
    const auto addSwitch = [this](Slot slot)
    {
        auto button = std::make_unique<PerformanceButton>();
        auto* target = button.get();
        button->onMenu = [this, slot, target]
        {
            auto& switches = *processor.standaloneMidiSwitches();
            juce::PopupMenu menu;
            menu.setLookAndFeel(&getLookAndFeel());
            const auto toggled = slot == Slot::count ? MidiSwitches::Target::rigBypass : MidiSwitches::rackTarget(slot);
            addMidiLearnActions(menu, switches, toggled, *this);
            if (const auto expression = MidiSwitches::expressionTarget(slot); expression != MidiSwitches::Target::none)
            {
                juce::PopupMenu expressionMenu;
                addMidiLearnActions(expressionMenu, switches, expression, *this);
                menu.addSubMenu("MIDI expression", expressionMenu);
            }
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target).withDeletionCheck(*target));
        };
        button->onClick = [this, slot]
        {
            const auto current = processor.routingState().chain;
            if (slot == Slot::count)
                processor.setRigBypassed(processor.getBypassParameter()->getValue() < 0.5f);
            else if (current.contains(slot))
                processor.triggerEffectFootswitch(slot);
            refresh(current);
        };
        switchGrid.addAndMakeVisible(*button);
        footswitches.push_back({ slot, std::move(button) });
    };
    for (const auto slot : chain.order)
        if (chain.contains(slot))
            addSwitch(slot);
    addSwitch(Slot::count);
    switchScroll.setViewPosition(0, 0);
    layoutLists();
}

void LiveView::recallPreset(int program)
{
    processor.recallMidiPreset(program);
    refresh(processor.routingState().chain);
}

void LiveView::stepPreset(int direction)
{
    if (presets.empty())
        return;
    const auto current = std::ranges::find(presets, selectedProgram, &PresetButton::program);
    const auto count = static_cast<int>(presets.size());
    const auto position = current == presets.end() ? (direction > 0 ? -1 : 0) : static_cast<int>(current - presets.begin());
    recallPreset(presets[static_cast<std::size_t>((position + direction + count) % count)].program);
}

void LiveView::refresh(const RackChain& chain)
{
    tuner.refresh();
    if (!isShowing())
        return;
    if (presets.empty())
        rebuildPresets();
    if (!displayedChain || *displayedChain != chain)
        rebuildFootswitches(chain);

    const auto name = processor.presetName();
    presetName.setText(name, juce::dontSendNotification);
    tempo.setText(String(processor.displayTempo(), 1) + " BPM", juce::dontSendNotification);
    notice.setText(processor.midiPresetError(), juce::dontSendNotification);
    const auto muted = processor.monitorMuted();
    mute.setButtonText(muted ? "Unmute output" : "Mute output");
    mute.setToggleState(muted, juce::dontSendNotification);
    mute.setTooltip(muted ? "Monitor output is muted" : "Silence the monitor while keeping recording and playback running");

    auto program = processor.activePresetProgram();
    if (program < 0)
    {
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
            reveal(presetScroll, *choice.button);
    }
    selectedProgram = program;

    const auto& switches = *processor.standaloneMidiSwitches();
    for (const auto& [slot, button] : footswitches)
    {
        const auto bypass = slot == Slot::count;
        const auto enabled = bypass ? processor.getBypassParameter()->getValue() >= 0.5f : processor.effectEnabled(slot);
        const auto automatic = !bypass && enabled && processor.cabinetAutoBypassed(slot);
        const auto target = bypass ? MidiSwitches::Target::rigBypass : MidiSwitches::rackTarget(slot);
        const auto binding = switches.binding(target);
        String state = automatic ? "Auto-bypassed" : bypass ? (enabled ? "Bypassed" : "Processing") : (enabled ? "On" : "Off");
        auto highlighted = enabled && !automatic;
        if (effectOf(slot) == Effect::freeze && enabled)
        {
            const auto freeze = processor.freezeState(slot);
            state = Freeze::stateName(freeze);
            highlighted = freeze == Freeze::State::holding;
        }
        if (binding.kind != MidiSwitches::Kind::none)
            state += String::fromUTF8(" · ") + midiBindingText(binding);
        auto title = bypass ? String("Rig bypass") : slotTitle(slot, processor.ampModel(slot));
        if (effectOf(slot) == Effect::cabinet)
        {
            const auto asset = processor.assetStatus(slot);
            if (!asset.custom)
                title = String::fromUTF8(cabinetModels[index(asset.cabinet)].name) + (isDuplicate(slot) ? " 2" : "");
        }
        button->update(title, state, highlighted, "Right-click or Shift+F10 for MIDI Learn");
    }
}

void LiveView::paint(Graphics& graphics)
{
    graphics.fillAll(background);
    drawPanel(graphics, header);
    drawPanel(graphics, presetPanel);
    drawPanel(graphics, switchPanel);
    drawText(graphics, "Current preset", { header.getX() + 18, header.getY() + 12, 112, 18 }, 13.0f, secondary);
    drawText(graphics, "Presets", presetPanel.reduced(15, 9).removeFromTop(26), 18.0f, foreground);
    drawText(graphics, "Footswitches", switchPanel.reduced(15, 9).removeFromTop(26), 18.0f, foreground);
}

void LiveView::resized()
{
    auto area = getLocalBounds();
    header = area.removeFromTop(108);
    auto controls = header.reduced(16, 14);
    auto monitor = controls.removeFromRight(118);
    mute.setBounds(monitor.withSizeKeepingCentre(monitor.getWidth(), 56));
    controls.removeFromRight(gap);
    auto tuning = controls.removeFromRight(66);
    tunerButton.setBounds(tuning.withSizeKeepingCentre(tuning.getWidth(), 56));
    controls.removeFromRight(gap);
    auto beat = controls.removeFromRight(90);
    tempo.setBounds(beat.removeFromTop(30));
    tap.setBounds(beat.reduced(0, 4));
    controls.removeFromRight(gap * 2);
    auto forward = controls.removeFromRight(66);
    next.setBounds(forward.withSizeKeepingCentre(forward.getWidth(), 56));
    controls.removeFromRight(gap);
    auto back = controls.removeFromRight(76);
    previous.setBounds(back.withSizeKeepingCentre(back.getWidth(), 56));
    controls.removeFromRight(gap);
    controls.removeFromTop(19);
    notice.setBounds(controls.removeFromBottom(16));
    presetName.setBounds(controls);

    area.removeFromTop(gap);
    presetPanel = area.removeFromLeft(std::clamp(area.getWidth() / 4, 224, 360));
    area.removeFromLeft(gap);
    switchPanel = area;
    auto list = presetPanel.reduced(gap);
    list.removeFromTop(31);
    presetScroll.setBounds(list);
    auto switches = switchPanel.reduced(gap);
    aby.setBounds(switches.removeFromTop(31).removeFromRight(155).reduced(0, 2));
    if (tuner.isVisible())
    {
        tuner.setBounds(switches.removeFromTop(78));
        switches.removeFromTop(gap);
    }
    switchScroll.setBounds(switches);
    layoutLists();
}

void LiveView::layoutLists()
{
    constexpr int presetHeight = 62;
    const auto presetListHeight = static_cast<int>(presets.size()) * presetHeight;
    const auto presetWidth = std::max(0, presetScroll.getWidth() - (presetListHeight > presetScroll.getHeight() ? scrollBarWidth : 0));
    presetList.setSize(presetWidth, presetListHeight);
    for (std::size_t i = 0; i < presets.size(); ++i)
        presets[i].button->setBounds(0, static_cast<int>(i) * presetHeight, presetWidth, presetHeight - 5);
    const auto selected = std::ranges::find(presets, selectedProgram, &PresetButton::program);
    if (selected != presets.end())
        reveal(presetScroll, *selected->button);

    constexpr int switchHeight = 103;
    const auto columns = std::max(1, (switchScroll.getWidth() - scrollBarWidth + gap) / 184);
    const auto rows = (static_cast<int>(footswitches.size()) + columns - 1) / columns;
    const auto switchListHeight = rows * (switchHeight + gap);
    const auto gridWidth = std::max(0, switchScroll.getWidth() - (switchListHeight > switchScroll.getHeight() ? scrollBarWidth : 0));
    switchGrid.setSize(gridWidth, switchListHeight);
    for (std::size_t i = 0; i < footswitches.size(); ++i)
    {
        const auto column = static_cast<int>(i) % columns;
        const auto row = static_cast<int>(i) / columns;
        const auto left = column * (gridWidth + gap) / columns;
        const auto right = (column + 1) * (gridWidth + gap) / columns - gap;
        footswitches[i].button->setBounds(left, row * (switchHeight + gap), std::max(0, right - left), switchHeight);
    }
}
} // namespace cyfrin::ui
