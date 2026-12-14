#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace cyfrin
{
class Processor;
class Editor final : public juce::AudioProcessorEditor
{
public:
    struct WindowControls
    {
        virtual ~WindowControls() = default;
        virtual bool isWindowMaximized() const = 0;
        virtual void setWindowMaximized(bool enabled) = 0;
        virtual void showAudioSettings() = 0;
    };

    explicit Editor(Processor&);
    ~Editor() override;
    void setStandaloneInputStatus(bool available, bool muted);
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    struct Studio;
    std::unique_ptr<Studio> studio;
};
} // namespace cyfrin
