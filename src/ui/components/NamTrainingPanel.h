#pragma once

#include "features/neural-modeling/NamTraining.h"
#include "ui/components/ComparisonAudition.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <atomic>
#include <memory>

namespace cyfrin::ui
{
/// Local training controls. One worker owns the child process, evaluation and model export.
class NamTrainingPanel final : public juce::Component
{
public:
    /// Bind audition to the shared monitor transport and leave Python selection to the user.
    explicit NamTrainingPanel(Processor& processor);
    /// Stop audition and drain the training worker before the controls are destroyed.
    ~NamTrainingPanel() override;
    void resized() override;

    /// Update the pair for the next training request. A running job retains its original selection.
    void setWaveFiles(juce::File excitation, juce::File response);
    /// Stop comparison playback when the user leaves the Training tab or Capture workspace.
    void stopAudition();

private:
    /// Select a Python interpreter from a user-managed environment.
    void chooseInterpreter();
    /// Snapshot the request and launch validation and training on the worker.
    void startTraining();
    /// Request a worker-side stop without blocking the message thread.
    void cancelTraining();
    /// Show the phase and any current epoch reported by the trainer.
    void showProgress(NamTrainingProgress update);
    /// Choose and write the model destination while retaining the evaluated model for retry.
    void saveModel();
    /// Enable controls based on the selected files and the current worker job.
    void refreshControls();

    juce::TextButton choosePython { "Choose Python" }, train { "Train model" }, save { "Save .nam model" };
    juce::HyperlinkButton installation { "NAM installation guide", juce::URL("https://neural-amp-modeler.readthedocs.io/en/latest/installation.html") };
    juce::Label interpreterName, epochLabel;
    juce::Slider epochs;
    juce::TextEditor status;
    double progressValue = 0.0;
    juce::ProgressBar progress { progressValue };
    juce::File python, source, returnFile;
    std::unique_ptr<juce::FileChooser> chooser;
    std::shared_ptr<std::atomic<bool>> cancel;
    std::shared_ptr<const NamTrainingResult> finished;
    juce::ThreadPool worker { 1 };
    ComparisonAudition audition;
    int runningEpochs = 0;
    bool choosing = false, saving = false;
};
} // namespace cyfrin::ui
