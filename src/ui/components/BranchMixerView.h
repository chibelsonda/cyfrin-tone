#pragma once

#include "core/parameters/Preset.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>

namespace cyfrin { class Processor; }

namespace cyfrin::ui
{
/// Binds the parallel branches' level, pan, and mute controls to the rig.
class BranchMixerView final : public juce::Component
{
public:
    explicit BranchMixerView(Processor& processor);
    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    class Strip final : public juce::Component
    {
    public:
        Strip(Processor& processor, const std::array<Param, 3>& controls, juce::String branch);
        void paint(juce::Graphics& graphics) override;
        void resized() override;

    private:
        juce::String name;
        juce::Slider level, pan;
        juce::TextButton mute { "Mute" };
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> levelLink, panLink;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> muteLink;
    };

    Strip branchA, branchB;
};
} // namespace cyfrin::ui
