#pragma once

#include "features/neural-modeling/NamReampDevice.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace cyfrin::ui
{
/// Standalone NAM send/return controls. Decoding, reporting and exporting run on a file worker.
class NamReampPanel final : public juce::Component, private juce::Timer
{
public:
    /// Borrow the standalone device bridge, which outlives this panel, and initialize an unarmed hardware route.
    NamReampPanel(NamReampDevice& device, std::function<void()> openAudioSettings);
    /// Disarm the hardware send and drain file work before the panel is destroyed.
    ~NamReampPanel() override;
    void resized() override;

    /// Update the selected training source when the shared workspace file picker completes.
    void setTrainingFile(juce::File file);
    /// Stop any pending or active send before navigating away. Completed takes can still be saved.
    void deactivate();
    bool busy() const noexcept { return phase != Phase::idle; }
    std::function<void()> onBusyChange;
    /// Notify the capture workspace of the persisted source/return pair on the message thread.
    std::function<void(const juce::File&, const juce::File&)> onResponseSaved;

private:
    enum class Phase { idle, preparing, recording, checking, saving }; ///< UI job and transport phases.
    enum class Action { capture, checkReturn }; ///< Full take or a short rehearsal on the selected route.

    /// Prepare the requested buffers, then arm only if the same device route remains selected.
    void startRecording(Action action);
    /// Report the full WAV checks and driver events on a worker, retaining the raw return for export.
    void checkTake(NamReampTake&& take, int driverXRuns);
    /// Report rehearsal levels and driver events on a worker, retaining any earlier full take.
    void checkRehearsal(Wave&& response, int driverXRuns);
    /// Export a completed return through the background writer and keep it available if the write fails.
    void saveTake();
    /// Collect finished sends and driver events on the message thread, or interrupt if audio stops advancing.
    void timerCallback() override;
    /// Update the hardware port choices and clear acknowledgements when the routes change.
    void refreshRoutes();
    /// Update controls and notify the surrounding workspace when it can change the shared source.
    void updateControls();
    void visibilityChanged() override;

    NamReampDevice& reamp;
    NamReampDevice::Routes routes;
    juce::ComboBox send, receive;
    juce::Slider level;
    juce::Label deviceStatus, levelLabel;
    juce::ToggleButton connected { "Dedicated send connected and hardware direct monitoring off" };
    juce::TextButton settings { "Audio settings" }, record { "Start capture" }, save { "Save response WAV" },
        check { "Check return" };
    juce::TextEditor status;
    juce::File source, finishedSource;
    std::shared_ptr<const Wave> finished;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::ThreadPool worker { 1 };
    Phase phase = Phase::idle;
    Action action = Action::capture;
    std::uint64_t prepareId = 0;
    std::size_t lastFrame = 0;
    double lastProgressMs = 0.0;
    bool choosing = false;
};
} // namespace cyfrin::ui
