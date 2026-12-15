#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace cyfrin
{
class NamReampDevice;
class Processor;
}

namespace cyfrin::ui
{
class NamReampPanel;
class NamTrainingPanel;

/// Studio workspace for NAM capture preparation, direct standalone reamping and local model training.
class NamCaptureSetup final : public juce::Component
{
public:
    /// Create the workspace. A null reamp bridge leaves the offline tabs available without standalone recording.
    NamCaptureSetup(Processor& processor, NamReampDevice* reamp, std::function<void()> openAudioSettings);
    /// Drain the pending WAV-check job before releasing the workspace controls.
    ~NamCaptureSetup() override;
    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    enum class Mode { files, hardware, training }; ///< Workspace tabs sharing the selected WAV pair.
    /// Choose either the original v3 excitation or the rendered hardware return on the message thread.
    void chooseWave(juce::File& file, juce::Label& name, const juce::String& title);
    /// Snapshot the selected files and decode and check them on a worker.
    void checkRecordings();
    /// Enable controls only when their inputs are ready and no picker or check is active.
    void refreshControls();
    /// Swap between file checks, recording and training without losing the chosen files.
    void showMode(Mode mode);
    /// Make a saved return available to the file checker and trainer when it belongs to the selected source.
    void useSavedResponse(const juce::File& source, const juce::File& saved);
    void visibilityChanged() override;

    juce::Label heading, route, safety, exportHelp, excitationName, responseName;
    juce::HyperlinkButton trainer { "NAM trainer guide", juce::URL("https://neural-amp-modeler.readthedocs.io/en/latest/tutorials/gui.html") };
    juce::TextButton chooseExcitation { "Choose training WAV" }, chooseResponse { "Choose response WAV" }, check { "Check WAV pair" };
    juce::TextButton filesMode { "Check WAV files" }, hardwareMode { "Record hardware" }, trainingMode { "Training" };
    juce::TextEditor results;
    juce::File excitation, response;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::ThreadPool worker { 1 };
    std::unique_ptr<NamReampPanel> reampPanel;
    std::unique_ptr<NamTrainingPanel> trainingPanel;
    Mode mode = Mode::files;
    bool choosing = false, checking = false;
};
} // namespace cyfrin::ui
