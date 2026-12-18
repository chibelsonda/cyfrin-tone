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
const Colour muteBackground(0xff512b2d), muteText(0xfff5bbad);
} // namespace

LiveView::LiveView(Processor& owner)
    : processor(owner), tuner(owner.standalonePractice()->tuner()), aby(owner), setlists(owner), scenes(owner)
{
    presetName.setFont(font(23.0f, true));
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
    settings.setTooltip("Live preset transitions and MIDI navigation assignments");
    settings.onClick = [this] { showSettings(); };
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
    tunerButton.setTooltip("Show or hide the chromatic tuner");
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
                                                        &settings, &tap, &tunerButton, &mute, &setlists, &scenes,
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

void LiveView::showSettings()
{
    const auto safe = juce::Component::SafePointer(this);
    const auto selected = processor.liveTailMode();
    juce::PopupMenu menu, transition, navigation;
    transition.addItem("Keep matching tails", true, selected == Processor::LiveTailMode::keepMatching,
                       [safe] { if (safe) safe->processor.setLiveTailMode(Processor::LiveTailMode::keepMatching); });
    transition.addItem("Clear tails", true, selected == Processor::LiveTailMode::clear,
                       [safe] { if (safe) safe->processor.setLiveTailMode(Processor::LiveTailMode::clear); });
    menu.addSubMenu("Preset transitions", transition);
    auto& switches = *processor.standaloneMidiSwitches();
    juce::PopupMenu back, forward;
    addMidiLearnActions(back, switches, MidiSwitches::Target::livePrevious, *this);
    addMidiLearnActions(forward, switches, MidiSwitches::Target::liveNext, *this);
    navigation.addSubMenu("Previous preset", back);
    navigation.addSubMenu("Next preset", forward);
    menu.addSubMenu("MIDI navigation", navigation);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(settings).withDeletionCheck(*this));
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
    aby.setVisible(chain.parallel.active() || chain.graph.hasBlend());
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
    resized();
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
    mute.setIcon(muted ? IconButton::Icon::speakerOff : IconButton::Icon::speaker);
    mute.setToggleState(muted, juce::dontSendNotification);
    mute.setTooltip(muted ? "Unmute monitor output" : "Mute monitor output while recording and playback continue");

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

/// Group the current preset, navigation, tempo, and monitor tools in a compact performance header.
void LiveView::resized()
{
    auto area = getLocalBounds();
    header = area.removeFromTop(58);
    auto controls = header.reduced(12, 0).withTrimmedTop(4);
    auto row = controls.removeFromTop(compactButtonHeight + 4).reduced(0, 2);
    const auto place = [&row](juce::Component& component, int width)
    {
        component.setBounds(row.removeFromRight(width));
        row.removeFromRight(4);
    };
    place(settings, 34);
    place(mute, 34);
    place(tunerButton, 34);
    row.removeFromRight(8);
    place(tap, 76);
    place(tempo, 84);
    place(next, 32);
    place(previous, 32);
    presetName.setBounds(row);
    nextAssets.setBounds(controls.removeFromRight(82));
    currentCue.setBounds(controls.removeFromLeft(std::min(260, controls.getWidth() / 2)));
    notice.setBounds(controls);

    presetPanel = area.removeFromLeft(std::clamp(area.getWidth() / 4, 224, 360));
    switchPanel = area;
    auto list = presetPanel.reduced(gap);
    list.removeFromTop(31);
    setlists.setBounds(list.removeFromTop(30));
    list.removeFromTop(8);
    presetScroll.setBounds(list);
    auto switches = switchPanel.reduced(gap);
    auto sceneRow = switches.removeFromTop(30);
    sceneRow.removeFromLeft(116);
    if (aby.isVisible())
    {
        aby.setBounds(sceneRow.removeFromRight(155).reduced(0, 2));
        sceneRow.removeFromRight(gap);
    }
    scenes.setBounds(sceneRow.removeFromLeft(std::min(sceneRow.getWidth(), 400)).reduced(0, 2));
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

    constexpr int switchHeight = 81;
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
