#pragma once

#include "features/presets/PresetMetadata.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace cyfrin::ui
{
/// Preset name and metadata row with separate favorite feedback and selection affordances.
class PresetRow final : public juce::Button
{
public:
    PresetRow(juce::String name, juce::String description, PresetMetadata metadata = {});

    const juce::String& subtitle() const noexcept { return description; }
    const PresetMetadata& metadata() const noexcept { return labels; }
    void setAction(juce::String icon, const juce::String& label,
                   std::function<void(juce::Component&)> invoke, bool highlighted = false);

private:
    void resized() override;
    void paintButton(juce::Graphics& graphics, bool hovered, bool down) override;

    juce::String description;
    PresetMetadata labels;
    juce::TextButton action;
};
} // namespace cyfrin::ui
