#include "ui/components/neural-modeling/NamTrainingPanel.h"

#include "infrastructure/devices/AudioFileWriter.h"
#include "ui/components/neural-modeling/NamCaptureReport.h"
#include "ui/theme/StudioTheme.h"

#include <array>
#include <exception>

namespace cyfrin::ui
{
namespace
{
constexpr int uncategorizedId = static_cast<int>(NamCategory::unknown) + 1;
} // namespace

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
    categoryLabel.setText("Capture type", juce::dontSendNotification);
    category.setTitle("Capture type");
    category.setTooltip("Tag the exported model. Choose a type with cabinet only if the recorded return includes a cabinet.");
    for (std::size_t index = 0; index < namCategoryNames.size(); ++index)
    {
        // Power amp is an import category in Cyfrin and has no corresponding NAM 0.13 gear type.
        if (index != static_cast<std::size_t>(NamCategory::powerAmp))
            category.addItem(namCategoryNames[index], static_cast<int>(index) + 1);
    }
    category.setSelectedId(uncategorizedId, juce::dontSendNotification);
    installation.setColour(juce::HyperlinkButton::textColourId, accent);
    installation.setFont(font(13.0f), false, juce::Justification::centredLeft);
    status.setTitle("NAM training status and validation");
    status.setMultiLine(true, true);
    status.setReadOnly(true);
    status.setScrollbarsShown(true);
    status.setFont(font(14.0f));
    status.setIndents(10, 7);
    status.setColour(juce::TextEditor::backgroundColourId, recessed);
    status.setText("Choose both WAV files. To compare an existing model, select Audition saved .nam. "
                   "To train a new model locally, choose a Python environment with the NAM trainer installed.", false);
    progress.setTitle("NAM training progress");
    progress.setPercentageDisplay(false);
    progress.setColour(juce::ProgressBar::backgroundColourId, raised);
    progress.setColour(juce::ProgressBar::foregroundColourId, accent);

    choosePython.onClick = [this] { chooseInterpreter(); };
    train.onClick = [this] { if (cancel) cancelJob(); else startComparison(); };
    compare.onClick = [this] { if (cancel) cancelJob(); else chooseSavedModel(); };
    save.onClick = [this] { saveModel(); };
    for (auto* control : std::array<juce::Component*, 11> { &choosePython, &interpreterName, &installation, &epochLabel,
                                                           &epochs, &categoryLabel, &category, &train, &save, &compare, &status })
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

/** @brief Keep training and export settings inline and leave room for the held-out validation report. */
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
    epochRow.removeFromLeft(20);
    categoryLabel.setBounds(epochRow.removeFromLeft(90));
    category.setBounds(epochRow.removeFromLeft(220).reduced(0, 3));
    area.removeFromTop(8);
    auto actions = area.removeFromTop(desktopButtonHeight);
    train.setBounds(actions.removeFromLeft(145));
    actions.removeFromLeft(8);
    save.setBounds(actions.removeFromLeft(145));
    actions.removeFromLeft(8);
    compare.setBounds(actions.removeFromLeft(155));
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

void NamTrainingPanel::chooseSavedModel()
{
    const auto location = returnFile.getParentDirectory();
    chooser = std::make_unique<juce::FileChooser>("Choose a saved NAM model to audition", location, "*.nam", true, false, this);
    choosing = true;
    refreshControls();
    const juce::Component::SafePointer<NamTrainingPanel> safe(this);
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe](const juce::FileChooser& picker)
        {
            if (safe == nullptr)
                return;
            safe->choosing = false;
            if (auto selected = picker.getResult(); selected != juce::File())
                safe->startComparison(std::move(selected));
            else
                safe->refreshControls();
        });
}

void NamTrainingPanel::startComparison(juce::File savedModel)
{
    const NamTrainingRequest request { python, source, returnFile, static_cast<int>(epochs.getValue()) };
    cancel = std::make_shared<std::atomic<bool>>(false);
    runningEpochs = request.epochs;
    checkingSavedModel = savedModel != juce::File();
    audition.stop();
    status.setText(checkingSavedModel ? "Checking model  " + savedModel.getFileName()
                                    : "Training return  " + request.response.getFileName(), false);
    showProgress({ NamTrainingProgress::Stage::checking });
    refreshControls();
    resized();

    const juce::Component::SafePointer<NamTrainingPanel> safe(this);
    worker.addJob(std::function<void()>([safe, request, token = cancel, savedModel = std::move(savedModel), saved = checkingSavedModel]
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
            auto evaluated = saved ? compareSavedNam(savedModel, request.excitation, request.response, canceled, report)
                                   : runNamTraining(request, canceled, report);
            if (evaluated)
            {
                result = std::make_shared<NamTrainingResult>(std::move(*evaluated));
                if (saved)
                    message = "Compared model  " + savedModel.getFileName() + "\n";
                message += "Compared return  " + request.response.getFileName()
                    + (saved ? "\nClosing-passage error-to-signal ratio  " : "\nValidation error-to-signal ratio  ")
                    + String(result->evaluation.errorToSignalRatio, 4)
                    + "\nLower values indicate a closer fit to the recorded return.\n\n" + describeNamCaptureCheck(result->capture);
            }
        }
        catch (const std::exception& failure) { message = String::fromUTF8(failure.what()); }
        juce::MessageManager::callAsync([safe, token, result = std::move(result), message = std::move(message), saved]
        {
            if (safe == nullptr || safe->cancel != token)
                return;
            const auto stopped = token->load();
            safe->cancel.reset();
            if (!stopped && result)
            {
                safe->finished = result;
                safe->category.setSelectedId(uncategorizedId, juce::dontSendNotification);
                safe->completedReport = message;
                safe->audition.setSource([result](unsigned rate, std::stop_token stop)
                {
                    return prepareNamTrainingComparison(result->evaluation, rate, stop);
                }, saved ? "saved model" : "trained model", "hardware return");
            }
            auto outcome = stopped ? String(saved ? "Evaluation canceled." : "Training canceled.") : message;
            if ((!result || stopped) && safe->completedReport.isNotEmpty())
                outcome += "\n\n" + safe->completedReport;
            safe->status.setText(outcome, false);
            safe->status.setCaretPosition(0);
            safe->refreshControls();
            safe->resized();
        });
    }));
}

void NamTrainingPanel::cancelJob()
{
    cancel->store(true);
    progressValue = -1.0;
    progress.setTextToDisplay(checkingSavedModel ? "Canceling evaluation" : "Canceling training");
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
                const auto type = static_cast<NamCategory>(safe->category.getSelectedId() - 1);
                safe->saving = true;
                safe->worker.addJob(std::function<void()>([safe, model = safe->finished, destination, type]
                {
                    const auto saved = exportNamTraining(*model, destination, type);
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
    const auto hasPair = source != juce::File() && returnFile != juce::File();
    choosePython.setEnabled(available);
    epochs.setEnabled(available);
    train.setEnabled(cancel ? !checkingSavedModel && !cancel->load() : available && hasPair && python != juce::File());
    train.setButtonText(cancel && !checkingSavedModel ? "Cancel training" : "Train model");
    compare.setEnabled(cancel ? checkingSavedModel && !cancel->load() : available && hasPair);
    compare.setButtonText(cancel && checkingSavedModel ? "Cancel evaluation" : "Audition saved .nam");
    save.setEnabled(available && finished && !finished->model.empty());
    category.setEnabled(save.isEnabled());
    audition.setEnabled(!cancel);
    progress.setVisible(cancel != nullptr);
}
} // namespace cyfrin::ui
