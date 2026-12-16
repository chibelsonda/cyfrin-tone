#include "ui/components/looper/LooperView.h"

#include "apps/plugin/Processor.h"
#include "features/looper/LoopExport.h"
#include "features/looper/LooperFootswitch.h"
#include "infrastructure/devices/AudioFilePlayer.h"
#include "ui/controls/MidiSwitchMenu.h"
#include "ui/controls/TransportTime.h"
#include "ui/theme/StudioTheme.h"

#include <algorithm>
#include <array>
#include <exception>

namespace cyfrin::ui
{
namespace
{
using State = PerformanceLooper::State;
using Command = PerformanceLooper::Command;

const char* statusText(PerformanceLooper::Status status)
{
    switch (status.state)
    {
        case State::unavailable: return "Audio device unavailable";
        case State::empty: return "Ready to record";
        case State::recording: return status.queuedEnd > 0 ? "Finishing at bar end" : "Recording";
        case State::playing: return status.length == status.recordingLimit ? "Playing at length limit" : "Playing";
        case State::overdubbing: return "Overdubbing";
        case State::stopped: return "Stopped";
    }
    return {};
}

void updateTransportButton(juce::TextButton& button, bool enabled, bool active)
{
    // JUCE ignores changes to a button's toggle state while it is disabled.
    if (button.getToggleState() != active)
    {
        button.setEnabled(true);
        button.setToggleState(active, juce::dontSendNotification);
    }
    button.setEnabled(enabled);
}

} // namespace

LooperView::LooperView(Processor& processor)
    : looper(*processor.standaloneLooper()), midiSwitches(*processor.standaloneMidiSwitches()),
      audition(*processor.standalonePlayback())
{
    setOpaque(true);
    setTitle("Looper");
    for (auto* button : { &record, &play, &overdub, &stop, &undo, &redo, &clear, &exportButton })
        addAndMakeVisible(*button);

    record.setColour(juce::TextButton::buttonColourId, amberDark);
    record.setTooltip("Capture the guitar through the current rig");
    play.setTooltip("Finish recording and start the loop, or replay a saved loop from the beginning");
    overdub.setTooltip("Record a layer at the captured speed. Turn off Tempo sync to overdub at a different BPM.");
    stop.setTooltip("Stop and keep the loop");
    undo.setTooltip("Remove the most recent overdub");
    redo.setTooltip("Restore the most recently undone overdub");
    clear.setTooltip("Discard the loop");
    record.onClick = [this] { send(Command::record); };
    play.onClick = [this] { send(Command::play); };
    overdub.onClick = [this] { send(Command::overdub); };
    stop.onClick = [this] { send(Command::stop); };
    undo.onClick = [this] { send(Command::undo); };
    redo.onClick = [this] { send(Command::redo); };
    clear.onClick = [this] { send(Command::clear); };
    exportButton.setTooltip("Save the recorded loop and its overdubs as a stereo WAV");
    exportButton.onClick = [this] { chooseExportFile(); };
    exportNotice.setFont(font(12.0f));
    exportNotice.setColour(juce::Label::textColourId, secondary);
    addAndMakeVisible(exportNotice);
    midiButton.setTooltip("Enable or learn MIDI footswitch assignments");
    midiButton.onClick = [this] { showFootswitchMenu(); };
    addAndMakeVisible(midiButton);

    quantize.setTooltip("Finish the first recording at the end of a 4/4 bar using the Practice tempo at Record");
    quantize.setClickingTogglesState(true);
    quantize.setToggleState(looper.barQuantization(), juce::dontSendNotification);
    quantize.onClick = [this] { looper.setBarQuantization(quantize.getToggleState()); };
    addAndMakeVisible(quantize);

    tempoSync.setTooltip("Follow the Practice BPM with a whole-bar recording. Pitch follows playback speed.");
    tempoSync.setClickingTogglesState(true);
    tempoSync.setToggleState(looper.tempoSync(), juce::dontSendNotification);
    tempoSync.onClick = [this] { looper.setTempoSync(tempoSync.getToggleState()); };
    addAndMakeVisible(tempoSync);

    levelLabel.setText("Loop level", juce::dontSendNotification);
    levelLabel.setColour(juce::Label::textColourId, secondary);
    levelLabel.setFont(font(13.0f));
    level.setTitle("Loop playback level");
    level.setTooltip("Adjust loop playback. Minimum level mutes the loop. Double-click to reset.");
    level.setSliderStyle(juce::Slider::LinearHorizontal);
    level.setTextBoxStyle(juce::Slider::TextBoxRight, false, 70, 25);
    level.setRange(PerformanceLooper::minimumLevel, PerformanceLooper::maximumLevel, 0.1);
    level.setTextValueSuffix(" dB");
    level.setDoubleClickReturnValue(true, PerformanceLooper::maximumLevel);
    level.setValue(looper.level(), juce::dontSendNotification);
    level.setColour(juce::Slider::thumbColourId, accent);
    level.setColour(juce::Slider::trackColourId, copperEdge);
    level.setColour(juce::Slider::backgroundColourId, inactive);
    level.onValueChange = [this] { looper.setLevel(static_cast<float>(level.getValue())); };
    addAndMakeVisible(levelLabel);
    addAndMakeVisible(level);

    timerCallback();
    startTimerHz(24);
}

LooperView::~LooperView()
{
    midiSwitches.cancelLooperLearn();
    exportJobs.removeAllJobs(true, -1);
}

void LooperView::visibilityChanged()
{
    if (!isVisible())
        midiSwitches.cancelLooperLearn();
}

void LooperView::showFootswitchMenu()
{
    const auto enabled = midiSwitches.looperEnabled();
    const auto learning = midiSwitches.learning();
    juce::PopupMenu menu;
    const juce::Component::SafePointer<LooperView> safe(this);
    menu.addItem("Enable MIDI footswitches", true, enabled, [safe, enabled]
    {
        if (auto* view = safe.getComponent())
            view->midiSwitches.setLooperEnabled(!enabled);
    });
    menu.addSeparator();
    for (std::size_t i = 0; i < looperFootswitchLabels.size(); ++i)
    {
        const auto action = static_cast<MidiSwitches::Target>(i);
        const auto label = "Learn " + juce::String(looperFootswitchLabels[i]) + "  (" + midiBindingText(midiSwitches.binding(action)) + ")";
        menu.addItem(label, true, learning == action, [safe, action]
        {
            if (auto* view = safe.getComponent())
                view->midiSwitches.learn(action);
        });
    }
    menu.addSeparator();
    if (learning != MidiSwitches::Target::none)
        menu.addItem("Cancel MIDI Learn", [safe]
        {
            if (auto* view = safe.getComponent())
                view->midiSwitches.learn(MidiSwitches::Target::none);
        });
    menu.addItem("Reset default assignments", [safe]
    {
        if (auto* view = safe.getComponent())
            view->midiSwitches.resetLooper();
    });
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&midiButton).withDeletionCheck(*this));
}

void LooperView::chooseExportFile()
{
    exporting = true;
    exportNotice.setText({}, juce::dontSendNotification);
    exportNotice.setTooltip({});
    timerCallback();

    auto suggested = lastExport;
    if (suggested == juce::File{})
    {
        auto directory = juce::File::getSpecialLocation(juce::File::userMusicDirectory);
        if (!directory.isDirectory())
            directory = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
        suggested = directory.getNonexistentChildFile("Cyfrin Loop", ".wav", false);
    }

    exportChooser = std::make_unique<juce::FileChooser>("Export loop as WAV", suggested, "*.wav");
    constexpr auto flags = juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
        | juce::FileBrowserComponent::warnAboutOverwriting;
    exportChooser->launchAsync(flags, [safe = juce::Component::SafePointer<LooperView>(this)](const juce::FileChooser& selection)
    {
        auto* view = safe.getComponent();
        if (view == nullptr)
            return;

        auto file = selection.getResult();
        if (file == juce::File{})
        {
            view->exporting = false;
            view->timerCallback();
            return;
        }
        if (file.getFileExtension().isEmpty())
        {
            file = file.withFileExtension("wav");
            if (file.exists())
            {
                view->finishExport(file, juce::Result::fail("Select the existing WAV by name to confirm replacement."));
                return;
            }
        }

        view->exportNotice.setText("Exporting loop", juce::dontSendNotification);
        view->exportJobs.addJob([safe, looper = &view->looper, file]
        {
            const auto result = [&]
            {
                try
                {
                    return exportLoop(looper->copyRecording(), file);
                }
                catch (const std::exception& error)
                {
                    return juce::Result::fail(juce::String::fromUTF8(error.what()));
                }
            }();
            juce::MessageManager::callAsync([safe, file, result]
            {
                if (auto* editor = safe.getComponent())
                    editor->finishExport(file, result);
            });
        });
    });
}

void LooperView::finishExport(const juce::File& file, const juce::Result& result)
{
    exporting = false;
    if (result.wasOk())
        lastExport = file;
    const auto message = result.wasOk() ? "Exported " + file.getFullPathName() : result.getErrorMessage();
    exportNotice.setText(message, juce::dontSendNotification);
    exportNotice.setTooltip(message);
    timerCallback();
}

void LooperView::send(Command command)
{
    if (command == Command::record || command == Command::play)
        audition.pause();
    looper.request(command);
}

void LooperView::timerCallback()
{
    status = looper.status();
    const auto recording = status.state == State::recording;
    const auto overdubbing = status.state == State::overdubbing;
    const auto playing = status.state == State::playing || overdubbing;
    const auto stored = status.state == State::stopped;
    updateTransportButton(record, status.state == State::empty, recording);
    updateTransportButton(play, (recording && status.length > 0 && status.queuedEnd == 0) || stored, playing);
    updateTransportButton(overdub, playing && status.playbackSpeed == 1.0, overdubbing);
    stop.setEnabled(recording || playing);
    const auto available = status.state != State::unavailable;
    undo.setEnabled(available && status.canUndo);
    redo.setEnabled(available && status.canRedo);
    quantize.setEnabled(!recording);
    const auto learning = midiSwitches.learning() < MidiSwitches::Target::rigBypass;
    midiButton.setButtonText(learning ? "Listening for MIDI" : "MIDI footswitch");
    midiButton.setToggleState(learning || midiSwitches.looperEnabled(), juce::dontSendNotification);
    tempoSync.setEnabled(!overdubbing && (status.capturedBars > 0
                                         || (status.state == State::empty && looper.barQuantization())));
    clear.setEnabled(recording || playing || stored);
    exportButton.setEnabled(!exporting && !recording && !overdubbing && status.length > 0);
    if (isShowing())
    {
        repaint(heading);
        repaint(timeline);
    }
}

/// Draw the looper as a transport strip, recording lane and lower settings strip.
void LooperView::paint(juce::Graphics& graphics)
{
    graphics.fillAll(recessed);
    drawChrome(graphics, getLocalBounds().withHeight(timeline.getY()), false);
    auto dock = getLocalBounds().withTop(level.getY() - 6);
    drawChrome(graphics, dock, true);
    drawText(graphics, "Looper", heading, 22.0f, foreground, juce::Justification::centredLeft, true);
    const auto active = status.state == State::recording || status.state == State::playing || status.state == State::overdubbing;
    drawText(graphics, statusText(status), heading, 13.0f, active ? accent : secondary, juce::Justification::centredRight);

    if (status.state == State::unavailable)
        return;
    const auto layingDownLoop = status.state == State::empty || status.state == State::recording;
    auto total = status.length;
    if (status.state == State::empty)
        total = status.capacity;
    else if (status.state == State::recording)
        total = status.queuedEnd > 0 ? status.queuedEnd : status.recordingLimit;
    const auto current = layingDownLoop ? status.length : status.position;
    auto rail = timeline.reduced(0, 12);
    const auto times = rail.removeFromTop(36);
    const auto effectiveRate = status.sampleRate * status.playbackSpeed;
    drawText(graphics, transportTime(current / effectiveRate) + "  /  " + transportTime(total / effectiveRate),
             times, 17.0f, foreground);
    const auto track = rail.removeFromTop(12).toFloat();
    graphics.setColour(raised);
    graphics.fillRect(track);
    if (total > 0 && current > 0)
    {
        graphics.setColour(accent);
        graphics.fillRect(track.withWidth(track.getWidth() * static_cast<float>(current) / static_cast<float>(total)));
    }
}

/// Fit transport controls near the heading and leave the center width for loop progress.
void LooperView::resized()
{
    auto body = getLocalBounds().reduced(16, 8);
    heading = body.removeFromTop(34);
    midiButton.setBounds(heading.withSizeKeepingCentre(126, compactButtonHeight));
    exportNotice.setBounds(body.removeFromBottom(22));
    auto levelRow = body.removeFromBottom(compactButtonHeight + 4);
    tempoSync.setBounds(levelRow.removeFromRight(116).reduced(0, 2));
    levelRow.removeFromRight(8);
    quantize.setBounds(levelRow.removeFromRight(116).reduced(0, 2));
    levelRow.removeFromRight(14);
    levelLabel.setBounds(levelRow.removeFromLeft(85));
    level.setBounds(levelRow.removeFromLeft(std::min(340, levelRow.getWidth())));
    body.removeFromTop(5);
    auto controls = body.removeFromTop(desktopButtonHeight);
    controls = controls.withWidth(std::min(760, controls.getWidth()));
    body.removeFromTop(7);
    timeline = body;
    constexpr int gap = 8;
    const std::array buttons { &record, &play, &overdub, &stop, &undo, &redo, &clear, &exportButton };
    const auto buttonCount = static_cast<int>(buttons.size());
    for (int i = 0; i < buttonCount; ++i)
    {
        const auto remaining = buttonCount - i;
        const auto width = (controls.getWidth() - (remaining - 1) * gap) / remaining;
        buttons[static_cast<std::size_t>(i)]->setBounds(controls.removeFromLeft(width));
        controls.removeFromLeft(gap);
    }
}
} // namespace cyfrin::ui
