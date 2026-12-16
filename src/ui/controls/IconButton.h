#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace cyfrin::ui
{
/// Text-button interaction and accessibility with a custom glyph drawn in place of a visible label.
class IconButton : public juce::TextButton
{
public:
    /// Available glyphs for icon buttons across the Studio.
    enum class Icon
    {
        none, record, play, pause, stop, settings, video, videoOff, folder, panelLeft, panelRight, spectrum, scope, tuner,
        chevronLeft, chevronRight, chevronUp, chevronDown, skipToStart, skipToEnd, mixer, speaker, speakerOff, metronome,
        undo, redo, listView, tileView, allGear, ampHead, stompbox, speakerCabinet, verticalEllipsis
    };

    /// Keep the label available to accessibility and optionally draw it beside the glyph.
    IconButton(const juce::String& label = {}, Icon icon = Icon::none, bool showLabel = false);
    /// Change the glyph and repaint the button.
    void setIcon(Icon icon);
    /// Set the optional custom glyph color.
    void setIconColour(juce::Colour colour);

private:
    void paintButton(juce::Graphics& graphics, bool highlighted, bool pressed) override;

    Icon icon = Icon::none;
    bool showLabel;
    juce::Colour iconColour, artworkColour = juce::Colours::black;
    std::unique_ptr<juce::Drawable> artwork;
};
} // namespace cyfrin::ui
