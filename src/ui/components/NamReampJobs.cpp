#include "ui/components/NamReampPanel.h"

#include "features/neural-modeling/NamCaptureCheck.h"
#include "features/neural-modeling/NamReampFiles.h"
#include "ui/components/NamCaptureReport.h"
#include "ui/theme/StudioTheme.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <exception>

namespace cyfrin::ui
{
void NamReampPanel::startRecording()
{
    if (!record.isEnabled())
        return;
    const auto input = receive.getSelectedItemIndex();
    const auto output = send.getSelectedItemIndex();
    const auto revision = routes.revision;
    const auto gain = juce::Decibels::decibelsToGain(static_cast<float>(level.getValue()));
    const auto id = ++prepareId;
    phase = Phase::preparing;
    status.setText("Preparing the training WAV", false);
    updateControls();

    const juce::Component::SafePointer<NamReampPanel> safe(this);
    worker.addJob(std::function<void()>([safe, file = source, input, output, revision, gain, id]
    {
        std::shared_ptr<NamReampTake> prepared;
        String error;
        try
        {
            auto excitation = readNamTrainingWave(namWavePath(file));
            Wave response { excitation.rate, std::vector<float>(excitation.left.size()), {} };
            prepared = std::make_shared<NamReampTake>(NamReampTake { std::move(excitation), std::move(response) });
        }
        catch (const std::exception& failure) { error = String::fromUTF8(failure.what()); }

        // Only the message thread may arm a send. A late file decode cannot restart a canceled capture.
        juce::MessageManager::callAsync([safe, prepared = std::move(prepared), error = std::move(error), input, output, revision, gain, id]
        {
            if (safe == nullptr || safe->prepareId != id || !safe->isShowing())
                return;
            const auto failure = prepared ? safe->reamp.start(std::move(*prepared), revision, input, output, gain) : error;
            safe->phase = failure.isEmpty() ? Phase::recording : Phase::idle;
            safe->lastProgressMs = juce::Time::getMillisecondCounterHiRes();
            safe->lastFrame = 0;
            safe->status.setText(failure.isEmpty() ? "Recording the hardware return" : failure, false);
            safe->updateControls();
        });
    }));
}

void NamReampPanel::checkTake(NamReampTake&& take)
{
    finished = std::make_shared<Wave>(std::move(take.response));
    finishedSource = source;
    phase = Phase::checking;
    connected.setToggleState(false, juce::dontSendNotification);
    status.setText("Checking the recorded return", false);
    updateControls();
    const juce::Component::SafePointer<NamReampPanel> safe(this);
    worker.addJob(std::function<void()>([safe, captured = finished, excitation = std::make_shared<Wave>(std::move(take.source))]
    {
        String text;
        try { text = describeNamCaptureCheck(checkNamCapture(*excitation, *captured)); }
        catch (const std::exception& failure) { text = String("Could not check the completed take. ") + String::fromUTF8(failure.what()); }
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
