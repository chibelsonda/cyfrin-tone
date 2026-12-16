#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace cyfrin
{
class Processor;
class NamReampDevice;
/**
 * @brief Owns the shared JUCE studio UI for plug-in and standalone hosts.
 *
 * Studio components live on the message thread. The processor outlives them
 * and provides parameter attachments, rack commands, and audio telemetry.
 * WindowControls is implemented by the standalone host.
 */
class Editor final : public juce::AudioProcessorEditor
{
public:
    /// Standalone window operations provided to the editor by its owning wrapper.
    struct WindowControls
    {
        virtual ~WindowControls() = default;
        virtual bool isWindowMaximized() const = 0;
        virtual void setWindowMaximized(bool enabled) = 0;
        virtual void showAudioSettings() = 0;
        virtual NamReampDevice* namReampDevice() noexcept = 0;
    };

    explicit Editor(Processor&);
    ~Editor() override;
    /// Update the monitor status and access to standalone audio configuration from the message thread.
    void setStandaloneInputStatus(bool available, bool muted);
    /// Request Recorder shutdown on the message thread. Return true once recording and project placement are complete.
    bool prepareRecorderForQuit();
    void paint(juce::Graphics&) override;
    /// Choose the active workspace and lay out the scaled editor content within the current host bounds.
    void resized() override;
private:
    struct Studio;
    std::unique_ptr<Studio> studio;
};
} // namespace cyfrin
