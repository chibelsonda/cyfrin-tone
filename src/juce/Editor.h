#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace cyfrin
{
class Processor;
class Editor final : public juce::AudioProcessorEditor
{
public:
    explicit Editor(Processor&);
    ~Editor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void toggleFullscreen();
private:
    struct Studio;
    std::unique_ptr<Studio> studio;
};
} // namespace cyfrin
