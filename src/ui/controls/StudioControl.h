#pragma once

#include "core/parameters/Preset.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>

namespace cyfrin::ui
{
struct StudioControl
{
    enum class Style { rotary, fader, treadle };
    explicit StudioControl(const Parameter& parameter, Style style = Style::rotary, const juce::String& treadleSprite = {});
    void place(juce::Rectangle<int> area);
    void mount(juce::Rectangle<int> area, bool enabled);
    void show(bool visible);

    juce::Label title;
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

private:
    void setMounted(bool mounted);
};
} // namespace cyfrin::ui
