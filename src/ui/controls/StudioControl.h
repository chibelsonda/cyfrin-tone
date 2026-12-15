#pragma once

#include "core/parameters/Preset.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>

namespace cyfrin::ui
{
/// Owns a native slider, its label, and the binding to the slot parameter.
struct StudioControl
{
    enum class Style { rotary, fader, treadle };
    explicit StudioControl(const Parameter& parameter, Style style = Style::rotary, const juce::String& treadleSprite = {});
    /// Apply the stored anchor to a fitted panel and update the control's native bounds.
    void place(juce::Rectangle<int> area);
    /// Configure how the interactive control sits on the hardware artwork.
    void mount(juce::Rectangle<int> area);
    void show(bool visible);

    juce::Label title;
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

private:
    /// Switch between mounted panel presentation and the standalone precision control.
    void setMounted(bool mounted);
};
} // namespace cyfrin::ui
