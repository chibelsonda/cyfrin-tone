#include "ui/components/NamTrainingPanel.h"

#include "infrastructure/devices/AudioFileWriter.h"
#include "ui/components/NamCaptureReport.h"
#include "ui/theme/StudioTheme.h"

#include <array>
#include <exception>

namespace cyfrin::ui
{
NamTrainingPanel::NamTrainingPanel(Processor& processor) : audition(processor, worker)
{
    interpreterName.setText("Python environment with neural-amp-modeler 0.13.0", juce::dontSendNotification);
    epochLabel.setText("Epochs", juce::dontSendNotification);
    epochs.setTitle("Training epochs");
    epochs.setRange(1, maximumNamTrainingEpochs, 1);
    epochs.setValue(NamTrainingRequest{}.epochs);
    epochs.setSliderStyle(juce::Slider::LinearHorizontal);
    epochs.setTextBoxStyle(juce::Slider::TextBoxLeft, false, 50, 25);
    epochs.setColour(juce::Slider::trackColourId, accent);
    installation.setColour(juce::HyperlinkButton::textColourId, accent);
    installation.setFont(font(13.0f), false, juce::Justification::centredLeft);
    status.setTitle("NAM training status and validation");
    status.setMultiLine(true, true);
    status.setReadOnly(true);
    status.setScrollbarsShown(true);
    status.setFont(font(14.0f));
    status.setIndents(10, 7);
    status.setColour(juce::TextEditor::backgroundColourId, recessed);
    status.setText("Choose both WAV files and a Python environment with the NAM trainer installed. Training runs locally on the CPU.", false);
    progress.setTitle("NAM training progress");
    progress.setPercentageDisplay(false);
    progress.setColour(juce::ProgressBar::backgroundColourId, raised);
    progress.setColour(juce::ProgressBar::foregroundColourId, accent);

    choosePython.onClick = [this] { chooseInterpreter(); };
    train.onClick = [this] { if (cancel) cancelTraining(); else startTraining(); };
    save.onClick = [this] { saveModel(); };
    for (auto* control : std::array<juce::Component*, 8> { &choosePython, &interpreterName, &installation, &epochLabel,
                                                          &epochs, &train, &save, &status })
        addAndMakeVisible(*control);
    addChildComponent(progress);
    addChildComponent(audition);
    refreshControls();
}

NamTrainingPanel::~NamTrainingPanel()
{
    audition.clear();
    if (cancel)
        cancel->store(true);
    worker.removeAllJobs(true, -1);
}

/** @brief Keep the job and audition controls inline and leave room for the held-out validation report. */
void NamTrainingPanel::resized()
{
    auto area = getLocalBounds();
    auto pythonRow = area.removeFromTop(desktopButtonHeight);
    choosePython.setBounds(pythonRow.removeFromLeft(145));
    pythonRow.removeFromLeft(8);
    interpreterName.setBounds(pythonRow);
    installation.setBounds(area.removeFromTop(compactButtonHeight).removeFromLeft(170));
    auto epochRow = area.removeFromTop(desktopButtonHeight);
    epochLabel.setBounds(epochRow.removeFromLeft(65));
    epochs.setBounds(epochRow.removeFromLeft(220));
    area.removeFromTop(8);
    auto actions = area.removeFromTop(desktopButtonHeight);
    train.setBounds(actions.removeFromLeft(145));
    actions.removeFromLeft(8);
    save.setBounds(actions.removeFromLeft(145));
    actions.removeFromLeft(12);
    progress.setBounds(actions.reduced(0, 4));
    area.removeFromTop(10);
    if (audition.isVisible())
    {
        audition.setBounds(area.removeFromTop(desktopButtonHeight));
        area.removeFromTop(8);
    }
    status.setBounds(area.withHeight(std::min(260, area.getHeight())));
}

void NamTrainingPanel::setWaveFiles(juce::File excitation, juce::File response)
{
    source = std::move(excitation);
    returnFile = std::move(response);
    refreshControls();
}

void NamTrainingPanel::stopAudition() { audition.stop(); }

void NamTrainingPanel::chooseInterpreter()
{
    const auto location = python == juce::File() ? juce::File::getSpecialLocation(juce::File::userHomeDirectory) : python;
    chooser = std::make_unique<juce::FileChooser>("Choose the NAM environment's Python interpreter", location, "*", true, false, this);
    choosing = true;
    refreshControls();
    const juce::Component::SafePointer<NamTrainingPanel> safe(this);
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe](const juce::FileChooser& picker)
        {
            if (safe == nullptr)
                return;
            if (const auto file = picker.getResult(); file != juce::File())
            {
                safe->python = file;
                safe->interpreterName.setText(file.getFullPathName(), juce::dontSendNotification);
                safe->interpreterName.setTooltip(file.getFullPathName());
            }
            safe->choosing = false;
            safe->refreshControls();
        });
}

void NamTrainingPanel::startTraining()
{
    const NamTrainingRequest request { python, source, returnFile, static_cast<int>(epochs.getValue()) };
    cancel = std::make_shared<std::atomic<bool>>(false);
    runningEpochs = request.epochs;
    audition.clear();
    finished.reset();
    status.setText("Training return  " + returnFile.getFileName(), false);
    showProgress({ NamTrainingProgress::Stage::checking });
    refreshControls();
    resized();

    const juce::Component::SafePointer<NamTrainingPanel> safe(this);
    worker.addJob(std::function<void()>([safe, request, token = cancel]
    {
        const auto canceled = [&token] { return token->load() || audioFileJobCancelled(); };
        std::shared_ptr<const NamTrainingResult> result;
        String message;
        try
        {
            const auto report = [safe, token](NamTrainingProgress update)
            {
                juce::MessageManager::callAsync([safe, token, update]
                {
                    if (safe != nullptr && safe->cancel == token && !token->load())
                        safe->showProgress(update);
                });
            };
            if (auto trained = runNamTraining(request, canceled, report))
            {
                result = std::make_shared<NamTrainingResult>(std::move(*trained));
                message = "Compared return  " + request.response.getFileName()
                    + "\nValidation error-to-signal ratio  " + String(result->evaluation.errorToSignalRatio, 4)
                    + "\nLower values indicate a closer fit to the held-out return.\n\n" + describeNamCaptureCheck(result->capture);
            }
        }
        catch (const std::exception& failure) { message = String::fromUTF8(failure.what()); }
        if (canceled())
        {
            result.reset();
            message = "Training canceled.";
        }

        juce::MessageManager::callAsync([safe, token, result = std::move(result), message = std::move(message)]
        {
            if (safe == nullptr || safe->cancel != token)
                return;
            const auto stopped = token->load();
            safe->cancel.reset();
            if (!stopped)
                safe->finished = result;
            if (safe->finished)
                safe->audition.setSource([result](unsigned rate, std::stop_token stop)
                {
                    return prepareNamTrainingComparison(result->evaluation, rate, stop);
                }, "trained model", "hardware return");
            safe->status.setText(stopped ? String("Training canceled.") : message, false);
            safe->status.setCaretPosition(0);
            safe->refreshControls();
            safe->resized();
        });
    }));
}

void NamTrainingPanel::cancelTraining()
{
    cancel->store(true);
    progressValue = -1.0;
    progress.setTextToDisplay("Canceling training");
    refreshControls();
}

void NamTrainingPanel::showProgress(NamTrainingProgress update)
{
    using Stage = NamTrainingProgress::Stage;
    progressValue = -1.0;
    switch (update.stage)
    {
        case Stage::checking: progress.setTextToDisplay("Checking the WAV pair"); break;
        case Stage::starting: progress.setTextToDisplay("Starting NAM trainer"); break;
        case Stage::evaluating: progress.setTextToDisplay("Evaluating NAM playback"); break;
        case Stage::training:
            if (update.epoch > 0)
            {
                progressValue = (update.epoch - 1 + update.epochPercent / 100.0) / runningEpochs;
                progress.setTextToDisplay("Epoch " + String(update.epoch) + " of " + String(runningEpochs));
            }
            else
                progress.setTextToDisplay("Training on CPU");
            break;
    }
}

void NamTrainingPanel::saveModel()
{
    const auto location = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("Cyfrin Capture.nam");
    chooser = std::make_unique<juce::FileChooser>("Save the trained NAM model", location, "*.nam", true, false, this);
    choosing = true;
    refreshControls();
    const juce::Component::SafePointer<NamTrainingPanel> safe(this);
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                             | juce::FileBrowserComponent::warnAboutOverwriting,
        [safe](const juce::FileChooser& picker)
        {
            if (safe == nullptr)
                return;
            safe->choosing = false;
            if (const auto destination = picker.getResult(); destination != juce::File())
            {
                safe->saving = true;
                safe->worker.addJob(std::function<void()>([safe, model = safe->finished, destination]
                {
                    const auto saved = exportNamTraining(*model, destination);
                    const auto message = saved.wasOk() ? "Saved " + destination.getFullPathName() : saved.getErrorMessage();
                    juce::MessageManager::callAsync([safe, message]
                    {
                        if (safe == nullptr)
                            return;
                        safe->saving = false;
                        safe->status.setText(safe->status.getText() + "\n\n" + message, false);
                        safe->refreshControls();
                    });
                }));
            }
            safe->refreshControls();
        });
}

void NamTrainingPanel::refreshControls()
{
    const auto available = cancel == nullptr && !choosing && !saving;
    choosePython.setEnabled(available);
    epochs.setEnabled(available);
    train.setEnabled(cancel ? !cancel->load() : available && python != juce::File() && source != juce::File() && returnFile != juce::File());
    train.setButtonText(cancel ? "Cancel training" : "Train model");
    save.setEnabled(available && finished != nullptr);
    progress.setVisible(cancel != nullptr);
}
} // namespace cyfrin::ui
