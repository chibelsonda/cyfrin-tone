#pragma once

#include "features/neural-modeling/NamTraining.h"
#include "ui/components/analyzer/ComparisonAudition.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <atomic>
#include <memory>

namespace cyfrin::ui
{
/// NAM training and saved-model comparison controls. File I/O and evaluation run on one worker.
class NamTrainingPanel final : public juce::Component
{
public:
    /// Bind audition to the shared monitor transport and leave Python selection to the user.
    explicit NamTrainingPanel(Processor& processor);
    /// Stop audition and drain the training worker before the controls are destroyed.
    ~NamTrainingPanel() override;
    void resized() override;

    /// Update the pair for the next request. A running job retains its original selection.
    void setWaveFiles(juce::File excitation, juce::File response);
    /// Stop comparison playback when the user leaves the Training tab or Capture workspace.
    void stopAudition();

private:
    /// Select a Python interpreter from a user-managed environment.
    void chooseInterpreter();
    /// Select a saved model and evaluate it with the current WAV pair.
    void chooseSavedModel();
    /// Snapshot the files and start a worker job. An empty model path starts a training run.
    void startComparison(juce::File savedModel = {});
    /// Request a worker-side stop without blocking the message thread.
    void cancelJob();
    /// Show the phase and any current epoch reported by the trainer.
    void showProgress(NamTrainingProgress update);
    /// Snapshot the export category and write the chosen destination, retaining the evaluated model for retry.
    void saveModel();
    /// Enable controls based on the selected files and the current worker job.
    void refreshControls();

    juce::TextButton choosePython { "Choose Python" }, train { "Train model" }, save { "Save .nam model" },
        compare { "Audition saved .nam" };
    juce::HyperlinkButton installation { "NAM installation guide", juce::URL("https://neural-amp-modeler.readthedocs.io/en/latest/installation.html") };
    juce::Label interpreterName, epochLabel, categoryLabel;
    juce::Slider epochs;
    juce::ComboBox category;
    juce::TextEditor status;
    double progressValue = 0.0;
    juce::ProgressBar progress { progressValue };
    juce::File python, source, returnFile;
    std::unique_ptr<juce::FileChooser> chooser;
    std::shared_ptr<std::atomic<bool>> cancel;
    std::shared_ptr<const NamTrainingResult> finished;
    juce::String completedReport; ///< Report for the retained A/B pair, even after a later job fails.
    juce::ThreadPool worker { 1 };
    ComparisonAudition audition;
    int runningEpochs = 0;
    bool choosing = false, saving = false, checkingSavedModel = false;
};
} // namespace cyfrin::ui
