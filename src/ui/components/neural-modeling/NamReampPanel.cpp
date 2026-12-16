#include "ui/components/neural-modeling/NamReampPanel.h"

#include "features/neural-modeling/NamCaptureCheck.h"
#include "ui/theme/StudioTheme.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>

namespace cyfrin::ui
{
NamReampPanel::NamReampPanel(NamReampDevice& device, std::function<void()> openAudioSettings) : reamp(device)
{
    send.setTextWhenNothingSelected("Choose send output");
    send.setTitle("Reamp send output");
    receive.setTextWhenNothingSelected("Choose return input");
    receive.setTitle("Reamp return input");
    levelLabel.setText("Send level", juce::dontSendNotification);
    level.setTitle("Reamp send level in decibels");
    level.setSliderStyle(juce::Slider::LinearHorizontal);
    level.setRange(-60.0, 0.0, 1.0);
    level.setValue(-30.0);
    level.setTextBoxStyle(juce::Slider::TextBoxRight, false, 66, 24);
    level.setTextValueSuffix(" dB");
    status.setTitle("Hardware capture status");
    status.setMultiLine(true, true);
    status.setReadOnly(true);
    status.setFont(font(14.0f));
    status.setIndents(10, 5);
    status.setColour(juce::TextEditor::backgroundColourId, recessed);
    status.setText("In Audio settings, mute audio input and app playback. Start with the hardware return gain low.\n"
                   "Check return runs a four-second level check. A full NAM v3 capture takes 3 minutes 10 seconds.", false);
    settings.onClick = [open = std::move(openAudioSettings)] { if (open) open(); };
    const auto selectionChanged = [this]
    {
        connected.setToggleState(false, juce::dontSendNotification);
        updateControls();
    };
    send.onChange = selectionChanged;
    receive.onChange = selectionChanged;
    connected.onClick = [this] { updateControls(); };
    record.onClick = [this]
    {
        if (phase == Phase::idle)
            startRecording(Action::capture);
        else
            deactivate();
    };
    check.onClick = [this]
    {
        if (phase == Phase::idle)
            startRecording(Action::checkReturn);
        else
            deactivate();
    };
    save.onClick = [this] { saveTake(); };
    for (auto* component : std::array<juce::Component*, 11> { &send, &receive, &level, &levelLabel, &deviceStatus,
                                                            &connected, &settings, &record, &save, &check, &status })
        addAndMakeVisible(*component);
    refreshRoutes();
    updateControls();
    startTimerHz(8);
}

NamReampPanel::~NamReampPanel()
{
    stopTimer();
    onBusyChange = {};
    deactivate();
    worker.removeAllJobs(true, -1);
}

/** @brief Keep the send and return selectors inline and leave the diagnostic text scrollable. */
void NamReampPanel::resized()
{
    auto area = getLocalBounds();
    auto deviceRow = area.removeFromTop(compactButtonHeight);
    settings.setBounds(deviceRow.removeFromRight(120));
    deviceStatus.setBounds(deviceRow);
    auto ports = area.removeFromTop(desktopButtonHeight).reduced(0, 2);
    send.setBounds(ports.removeFromLeft((ports.getWidth() - 8) / 2));
    ports.removeFromLeft(8);
    receive.setBounds(ports);
    auto gain = area.removeFromTop(compactButtonHeight);
    levelLabel.setBounds(gain.removeFromLeft(84));
    level.setBounds(gain.removeFromLeft(std::min(220, gain.getWidth())));
    connected.setBounds(area.removeFromTop(compactButtonHeight));
    auto actions = area.removeFromTop(desktopButtonHeight);
    record.setBounds(actions.removeFromLeft(145));
    actions.removeFromLeft(8);
    save.setBounds(actions.removeFromLeft(145));
    actions.removeFromLeft(8);
    check.setBounds(actions.removeFromLeft(145));
    area.removeFromTop(6);
    status.setBounds(area.withHeight(std::min(195, area.getHeight())));
}

void NamReampPanel::setTrainingFile(juce::File file)
{
    source = std::move(file);
    updateControls();
}

void NamReampPanel::deactivate()
{
    if (phase != Phase::preparing && phase != Phase::recording)
        return;
    ++prepareId;
    reamp.cancel();
    phase = Phase::idle;
    connected.setToggleState(false, juce::dontSendNotification);
    status.setText(action == Action::checkReturn ? "Return check stopped. The Studio mutes stay set in Audio settings."
                                                 : "Capture stopped. The Studio mutes stay set in Audio settings.", false);
    updateControls();
}

/** @brief Stop the raw send when the user switches to the file-check tab. */
void NamReampPanel::visibilityChanged()
{
    if (!isVisible())
        deactivate();
}

void NamReampPanel::timerCallback()
{
    if (!isShowing())
        return;
    if (phase != Phase::recording)
    {
        refreshRoutes();
        return;
    }

    const auto progress = reamp.progress();
    using State = NamReampTransport::State;
    if (progress.state == State::complete)
    {
        if (auto take = reamp.takeCompleted())
        {
            if (action == Action::checkReturn)
                checkRehearsal(std::move(take->audio.response), take->driverXRuns);
            else
                checkTake(std::move(take->audio), take->driverXRuns);
            return;
        }
    }
    if (progress.state != State::recording)
    {
        deactivate();
        status.setText("Audio device or settings interrupted the send. Check the route and try again.", false);
        return;
    }

    const auto now = juce::Time::getMillisecondCounterHiRes();
    if (lastFrame != progress.frames)
    {
        lastFrame = progress.frames;
        lastProgressMs = now;
    }
    if (now - lastProgressMs > 2500.0)
    {
        deactivate();
        status.setText("The audio device stopped returning samples. Check the device before trying again.", false);
        return;
    }

    const auto seconds = static_cast<int>(progress.frames / namV3SampleRate);
    const auto total = static_cast<int>(progress.total / namV3SampleRate);
    const auto peak = juce::Decibels::gainToDecibels(progress.peak, -120.0f);
    status.setText(String(action == Action::checkReturn ? "Checking return " : "Recording ")
                   + String(seconds) + " of " + String(total) + " seconds   |   Return peak "
                   + String(peak, 1) + " dBFS", false);
}

void NamReampPanel::refreshRoutes()
{
    auto next = reamp.routes();
    if (next.revision == routes.revision && next.rate == routes.rate && next.deviceName == routes.deviceName
        && next.inputs == routes.inputs && next.outputs == routes.outputs)
        return;

    routes = std::move(next);
    send.clear(juce::dontSendNotification);
    receive.clear(juce::dontSendNotification);
    send.addItemList(routes.outputs, 1);
    receive.addItemList(routes.inputs, 1);
    connected.setToggleState(false, juce::dontSendNotification);
    deviceStatus.setText(routes.rate == namV3SampleRate ? routes.deviceName + "   |   48 kHz"
                                                      : "Select a running 48 kHz device in Audio settings.", juce::dontSendNotification);
    updateControls();
}

void NamReampPanel::updateControls()
{
    const auto idle = phase == Phase::idle && !choosing;
    send.setEnabled(idle);
    receive.setEnabled(idle);
    level.setEnabled(idle);
    connected.setEnabled(idle);
    settings.setEnabled(idle);
    save.setEnabled(idle && finished != nullptr);
    const auto active = phase == Phase::preparing || phase == Phase::recording;
    const auto ready = idle && routes.rate == namV3SampleRate && source != juce::File()
        && connected.getToggleState() && send.getSelectedId() > 0 && receive.getSelectedId() > 0;
    const auto checkingReturn = active && action == Action::checkReturn;
    const auto capturing = active && action == Action::capture;
    record.setButtonText(capturing ? "Cancel capture" : "Start capture");
    record.setEnabled(capturing || ready);
    check.setButtonText(checkingReturn ? "Cancel check" : "Check return");
    check.setEnabled(checkingReturn || ready);
    if (onBusyChange)
        onBusyChange();
}
} // namespace cyfrin::ui
