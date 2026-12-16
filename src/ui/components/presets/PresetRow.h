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
    /// Row actions use a menu glyph or the outlined and filled states of the favorite star.
    enum class Action { menu, addFavorite, removeFavorite };

    PresetRow(juce::String name, juce::String description, PresetMetadata metadata = {});

    const juce::String& subtitle() const noexcept { return description; }
    const PresetMetadata& metadata() const noexcept { return labels; }
    /// Set the action glyph, accessible label, and click handler for the row's trailing control.
    void setAction(Action glyph, const juce::String& label, std::function<void(juce::Component&)> invoke);

private:
    /// Draws favorites directly on the preset row while retaining native button interaction.
    class ActionButton final : public juce::TextButton
    {
    public:
        /// Select a glyph and refresh its appearance.
        void setGlyph(Action next);

    private:
        void paintButton(juce::Graphics& graphics, bool hovered, bool down) override;
        Action glyph = Action::menu;
    };

    void resized() override;
    void paintButton(juce::Graphics& graphics, bool hovered, bool down) override;

    juce::String description;
    PresetMetadata labels;
    ActionButton action;
};
} // namespace cyfrin::ui
