#include "ui/components/live/LiveView.h"

#include "apps/plugin/Processor.h"
#include "features/practice/PracticeSession.h"
#include "ui/components/live/LivePerformanceButton.h"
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
constexpr int keepTailsItem = 1, clearTailsItem = 2;
const Colour muteBackground(0xff512b2d), muteText(0xfff5bbad);
} // namespace

LiveView::LiveView(Processor& owner)
    : processor(owner), tuner(owner.standalonePractice()->tuner()), aby(owner), setlists(owner), scenes(owner)
{
    presetName.setFont(font(32.0f, true));
    presetName.setMinimumHorizontalScale(0.68f);
    presetName.setColour(juce::Label::textColourId, foreground);
    presetName.setTitle("Current preset");
    currentCue.setFont(font(13.0f));
    currentCue.setMinimumHorizontalScale(0.8f);
    currentCue.setColour(juce::Label::textColourId, secondary);
    currentCue.setTitle("Current song and section");
    currentCue.setText("Current preset", juce::dontSendNotification);
    tempo.setFont(font(18.0f, true));
    tempo.setColour(juce::Label::textColourId, foreground);
    tempo.setJustificationType(juce::Justification::centred);
    tempo.setTitle("Current tempo");
    notice.setFont(font(13.0f));
    notice.setColour(juce::Label::textColourId, muteText);
    previous.setTitle("Previous Live preset");
    next.setTitle("Next Live preset");
    nextAssets.setText("Assets ready", juce::dontSendNotification);
    nextAssets.setTitle("Next preset assets ready");
    nextAssets.setFont(font(11.0f));
    nextAssets.setJustificationType(juce::Justification::centred);
    nextAssets.setColour(juce::Label::textColourId, secondary);
    previous.onClick = [this] { stepPreset(-1); };
    next.onClick = [this] { stepPreset(1); };
    presetTails.setTitle("Live preset transition");
    presetTails.addItem("Keep matching tails", keepTailsItem);
    presetTails.addItem("Clear tails", clearTailsItem);
    presetTails.setSelectedId(processor.liveTailMode() == Processor::LiveTailMode::clear ? clearTailsItem : keepTailsItem,
                              juce::dontSendNotification);
    presetTails.onChange = [this]
    {
        processor.setLiveTailMode(presetTails.getSelectedId() == clearTailsItem ? Processor::LiveTailMode::clear
                                                                               : Processor::LiveTailMode::keepMatching);
    };
    const auto addNavigationMenu = [this](MidiMenuButton& button, MidiSwitches::Target target)
    {
        button.onMenu = [this, anchor = &button, target]
        {
            juce::PopupMenu menu;
            menu.setLookAndFeel(&getLookAndFeel());
            addMidiLearnActions(menu, *processor.standaloneMidiSwitches(), target, *this);
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(anchor).withDeletionCheck(*anchor));
        };
    };
    addNavigationMenu(previous, MidiSwitches::Target::livePrevious);
    addNavigationMenu(next, MidiSwitches::Target::liveNext);
    setlists.onChange = [this](bool resetPosition)
    {
        if (resetPosition)
        {
            processor.standaloneMidiSwitches()->setLiveEnabled(false);
            setlistPosition = -1;
            setlistNotice.clear();
            presetScroll.setViewPosition(0, 0);
        }
        rebuildPresets();
        refresh(processor.routingState().chain);
        updateMidiSession();
        repaint();
    };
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

    for (auto* child : std::array<juce::Component*, 14> { &presetName, &currentCue, &tempo, &notice, &previous, &next,
                                                        &presetTails, &tap, &tunerButton, &mute, &setlists, &scenes,
                                                        &presetScroll, &switchScroll })
        addAndMakeVisible(*child);
    addChildComponent(tuner);
    addChildComponent(aby);
    addChildComponent(nextAssets);
    presetScroll.setViewedComponent(&presetList, false);
    switchScroll.setViewedComponent(&switchGrid, false);
    for (auto* scroll : { &presetScroll, &switchScroll })
    {
        scroll->setScrollBarsShown(true, false);
        scroll->setScrollBarThickness(scrollBarWidth);
    }
}

LiveView::~LiveView()
{
    stopTimer();
    processor.standaloneMidiSwitches()->setLiveEnabled(false);
    processor.preloadLivePreset({});
}

void LiveView::visibilityChanged()
{
    tuner.refresh();
    updateMidiSession();
    if (isShowing())
    {
        loadPresets();
        refresh(processor.routingState().chain);
    }
    else
        processor.preloadLivePreset({});
}

void LiveView::loadPresets()
{
    presetsLoaded = true;
    setlists.refresh();
    rebuildPresets();
    updateMidiSession();
}

void LiveView::updateMidiSession()
{
    const auto active = isShowing();
    processor.standaloneMidiSwitches()->setLiveEnabled(active);
    if (active)
    {
        if (!isTimerRunning())
            startTimerHz(120);
    }
    else
        stopTimer();
}

void LiveView::timerCallback()
{
    auto& switches = *processor.standaloneMidiSwitches();
    const auto active = isShowing();
    switches.setLiveEnabled(active);
    if (!active)
        return;
    constexpr int actionsPerTick = 4;
    for (int i = 0; i < actionsPerTick; ++i)
    {
        const auto action = switches.takeLiveAction();
        if (!action)
            break;
        if (const auto scene = MidiSwitches::liveSceneIndex(*action))
        {
            // A MIDI recall targets the current rig and leaves an empty scene slot untouched.
            if (processor.recallLiveScene(*scene))
                refresh(processor.routingState().chain);
        }
        else
            stepPreset(*action == MidiSwitches::Target::livePrevious ? -1 : 1);
    }
}

void LiveView::rebuildFootswitches(const RackChain& chain)
{
    displayedChain = chain;
    aby.setVisible(chain.parallel.active());
    footswitches.clear();
    const auto addSwitch = [this](Slot slot)
    {
        auto button = std::make_unique<LivePerformanceButton>();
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

void LiveView::refresh(const RackChain& chain)
{
    tuner.refresh();
    if (!isShowing())
        return;
    if (!presetsLoaded)
        loadPresets();
    if (!displayedChain || *displayedChain != chain)
        rebuildFootswitches(chain);

    const auto name = processor.presetName();
    presetName.setText(name, juce::dontSendNotification);
    tempo.setText(String(processor.displayTempo(), 1) + " BPM", juce::dontSendNotification);
    notice.setText(setlistNotice.isNotEmpty() ? setlistNotice : processor.midiPresetError(), juce::dontSendNotification);
    const auto muted = processor.monitorMuted();
    mute.setButtonText(muted ? "Unmute output" : "Mute output");
    mute.setToggleState(muted, juce::dontSendNotification);
    mute.setTooltip(muted ? "Monitor output is muted" : "Silence the monitor while keeping recording and playback running");

    refreshPresets();
    scenes.refresh(chain.included);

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

/// Draw the Live setlist and footswitch areas as adjoining regions under the performance toolbar.
void LiveView::paint(Graphics& graphics)
{
    graphics.fillAll(recessed);
    drawChrome(graphics, header, false);
    drawPanel(graphics, presetPanel);
    drawVerticalDivider(graphics, static_cast<float>(switchPanel.getX()), static_cast<float>(switchPanel.getY()),
                        static_cast<float>(switchPanel.getBottom()));
    drawText(graphics, "Presets", presetPanel.reduced(15, 9).removeFromTop(26), 18.0f, foreground);
    if (setlists.active() != nullptr && presets.empty())
        drawText(graphics, "Use Manage to add presets", presetScroll.getBounds().withHeight(34).reduced(5, 0),
                 13.0f, secondary);
    drawText(graphics, "Footswitches", switchPanel.reduced(15, 9).removeFromTop(26), 18.0f, foreground);
}

/** @brief Keep the preset policy beside navigation and the lookahead status under Next. */
void LiveView::resized()
{
    auto area = getLocalBounds();
    header = area.removeFromTop(92);
    auto controls = header.reduced(16, 10);
    auto monitor = controls.removeFromRight(118);
    mute.setBounds(monitor.withSizeKeepingCentre(monitor.getWidth(), desktopButtonHeight));
    controls.removeFromRight(gap);
    auto tuning = controls.removeFromRight(66);
    tunerButton.setBounds(tuning.withSizeKeepingCentre(tuning.getWidth(), desktopButtonHeight));
    controls.removeFromRight(gap);
    auto beat = controls.removeFromRight(90);
    tempo.setBounds(beat.removeFromTop(compactButtonHeight));
    tap.setBounds(beat.withSizeKeepingCentre(beat.getWidth(), desktopButtonHeight));
    controls.removeFromRight(gap * 2);
    auto forward = controls.removeFromRight(66);
    next.setBounds(forward.withSizeKeepingCentre(forward.getWidth(), desktopButtonHeight));
    nextAssets.setBounds(forward.withTop(next.getBottom()));
    controls.removeFromRight(gap);
    auto back = controls.removeFromRight(76);
    previous.setBounds(back.withSizeKeepingCentre(back.getWidth(), desktopButtonHeight));
    controls.removeFromRight(gap);
    auto tails = controls.removeFromRight(156);
    presetTails.setBounds(tails.withSizeKeepingCentre(tails.getWidth(), desktopButtonHeight));
    controls.removeFromRight(gap);
    currentCue.setBounds(controls.withHeight(20));
    controls.removeFromTop(15);
    notice.setBounds(controls.removeFromBottom(16));
    presetName.setBounds(controls);

    presetPanel = area.removeFromLeft(std::clamp(area.getWidth() / 4, 224, 360));
    switchPanel = area;
    auto list = presetPanel.reduced(gap);
    list.removeFromTop(31);
    setlists.setBounds(list.removeFromTop(30));
    list.removeFromTop(8);
    presetScroll.setBounds(list);
    auto switches = switchPanel.reduced(gap);
    aby.setBounds(switches.removeFromTop(31).removeFromRight(155).reduced(0, 2));
    auto sceneRow = switches.removeFromTop(34);
    scenes.setBounds(sceneRow.removeFromLeft(std::min(sceneRow.getWidth(), 440)));
    switches.removeFromTop(8);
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
    layoutPresets();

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
