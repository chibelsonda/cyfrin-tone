#include "ui/components/neural-modeling/NamReampPanel.h"

#include "features/neural-modeling/NamCaptureCheck.h"
#include "features/neural-modeling/NamReampCheck.h"
#include "features/neural-modeling/NamReampFiles.h"
#include "ui/components/neural-modeling/NamCaptureReport.h"
#include "ui/theme/StudioTheme.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <exception>

namespace cyfrin::ui
{
namespace
{
/// Format a linear full-scale measurement for the level-check report.
String checkLevel(float gain)
{
    return gain > 0.0f ? String(juce::Decibels::gainToDecibels(gain, -120.0f), 1) + " dBFS" : "Silence";
}

/// Explain a native driver event without assuming how many audio samples it affected.
String driverWarning(int count)
{
    if (count <= 0)
        return {};
    return "\n\nAudio driver overruns or underruns  " + String(count)
        + ". The return may contain dropouts. Check Audio settings and repeat the send.";
}
} // namespace

void NamReampPanel::startRecording(Action next)
{
    if (!(next == Action::checkReturn ? check : record).isEnabled())
        return;
    action = next;
    const auto rehearsal = action == Action::checkReturn;
    const auto input = receive.getSelectedItemIndex();
    const auto output = send.getSelectedItemIndex();
    const auto revision = routes.revision;
    const auto gain = juce::Decibels::decibelsToGain(static_cast<float>(level.getValue()));
    const auto id = ++prepareId;
    phase = Phase::preparing;
    status.setText(rehearsal ? "Preparing the return check" : "Preparing the training WAV", false);
    updateControls();

    const juce::Component::SafePointer<NamReampPanel> safe(this);
    worker.addJob(std::function<void()>([safe, file = source, input, output, revision, gain, id, rehearsal]
    {
        std::shared_ptr<NamReampTake> prepared;
        String error;
        try
        {
            auto excitation = readNamTrainingWave(namWavePath(file));
            if (rehearsal)
                prepared = std::make_shared<NamReampTake>(prepareNamReampCheck(excitation));
            else
            {
                Wave response { excitation.rate, std::vector<float>(excitation.left.size()), {} };
                prepared = std::make_shared<NamReampTake>(NamReampTake { std::move(excitation), std::move(response) });
            }
        }
        catch (const std::exception& failure) { error = String::fromUTF8(failure.what()); }

        // Only the message thread may arm a send. A late file decode cannot restart a canceled capture.
        juce::MessageManager::callAsync([safe, prepared = std::move(prepared), error = std::move(error), input, output, revision, gain, id, rehearsal]
        {
            if (safe == nullptr || safe->prepareId != id || !safe->isShowing())
                return;
            const auto failure = prepared ? safe->reamp.start(std::move(*prepared), revision, input, output, gain) : error;
            safe->phase = failure.isEmpty() ? Phase::recording : Phase::idle;
            safe->lastProgressMs = juce::Time::getMillisecondCounterHiRes();
            safe->lastFrame = 0;
            safe->status.setText(failure.isEmpty() ? (rehearsal ? "Checking the hardware return" : "Recording the hardware return") : failure, false);
            safe->updateControls();
        });
    }));
}

void NamReampPanel::checkRehearsal(Wave&& response, int driverXRuns)
{
    phase = Phase::checking;
    status.setText("Measuring the return", false);
    updateControls();
    const juce::Component::SafePointer<NamReampPanel> safe(this);
    worker.addJob(std::function<void()>([safe, captured = std::make_shared<const Wave>(std::move(response)), driverXRuns]
    {
        String text;
        try
        {
            const auto result = analyzeNamReampCheck(*captured);
            using Outcome = NamReampCheck::Outcome;
            switch (result.outcome)
            {
                case Outcome::signal:
                    text = driverXRuns == 0 ? "Return signal detected. You can start the full capture when ready."
                                            : "Return signal detected.";
                    break;
                case Outcome::lowReturn: text = "Low or missing return. Check the selected ports, cables, and hardware levels."; break;
                case Outcome::nearFullScale: text = "The return approached clipping. Lower the interface input gain and repeat the check."; break;
            }
            text += "\n\nReturn peak  " + checkLevel(result.peak) + "\nPlayback RMS  " + checkLevel(result.activeRms)
                + "\nLead-in RMS  " + checkLevel(result.quietRms);
        }
        catch (const std::exception& failure) { text = String::fromUTF8(failure.what()); }
        text += driverWarning(driverXRuns);
        juce::MessageManager::callAsync([safe, text = std::move(text)]
        {
            if (safe == nullptr)
                return;
            safe->phase = Phase::idle;
            safe->status.setText(text, false);
            safe->status.setCaretPosition(0);
            safe->updateControls();
        });
    }));
}

void NamReampPanel::checkTake(NamReampTake&& take, int driverXRuns)
{
    finished = std::make_shared<Wave>(std::move(take.response));
    finishedSource = source;
    phase = Phase::checking;
    connected.setToggleState(false, juce::dontSendNotification);
    status.setText("Checking the recorded return", false);
    updateControls();
    const juce::Component::SafePointer<NamReampPanel> safe(this);
    worker.addJob(std::function<void()>([safe, captured = finished, excitation = std::make_shared<Wave>(std::move(take.source)), driverXRuns]
    {
        String text;
        try { text = describeNamCaptureCheck(checkNamCapture(*excitation, *captured)); }
        catch (const std::exception& failure) { text = String("Could not check the completed take. ") + String::fromUTF8(failure.what()); }
        text += driverWarning(driverXRuns);
        text += "\n\nDisconnect the reamp routing before restoring monitoring in Audio settings.";
        juce::MessageManager::callAsync([safe, text = std::move(text)]
        {
            if (safe == nullptr)
                return;
            safe->phase = Phase::idle;
            safe->status.setText(text, false);
            safe->status.setCaretPosition(0);
            safe->updateControls();
        });
    }));
}

void NamReampPanel::saveTake()
{
    if (!finished || choosing || phase != Phase::idle)
        return;

    chooser = std::make_unique<juce::FileChooser>("Save NAM response", finishedSource.getSiblingFile("NAM Response.wav"), "*.wav", true, false, this);
    choosing = true;
    updateControls();
    const juce::Component::SafePointer<NamReampPanel> safe(this);
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                             | juce::FileBrowserComponent::warnAboutOverwriting,
        [safe](const juce::FileChooser& picker)
        {
            if (safe == nullptr)
                return;
            safe->choosing = false;
            if (const auto destination = picker.getResult(); destination != juce::File())
            {
                if (!destination.hasFileExtension("wav"))
                {
                    safe->status.setText("Use the .wav extension for the response file.", false);
                    safe->updateControls();
                    return;
                }
                safe->phase = Phase::saving;
                safe->worker.addJob(std::function<void()>([safe, captured = safe->finished, input = safe->finishedSource, destination]
                {
                    String message;
                    bool complete = false;
                    try
                    {
                        const auto saved = saveNamResponse(input, destination, *captured);
                        complete = saved.wasOk();
                        message = saved.wasOk() ? "Saved " + destination.getFullPathName() : saved.getErrorMessage();
                    }
                    catch (const std::exception& failure) { message = String::fromUTF8(failure.what()); }
                    juce::MessageManager::callAsync([safe, message, complete, input, destination]
                    {
                        if (safe == nullptr)
                            return;
                        safe->phase = Phase::idle;
                        safe->status.setText(safe->status.getText() + "\n\n" + message, false);
                        safe->updateControls();
                        if (complete && safe->onResponseSaved)
                            safe->onResponseSaved(input, destination);
                    });
                }));
            }
            safe->updateControls();
        });
}

} // namespace cyfrin::ui
