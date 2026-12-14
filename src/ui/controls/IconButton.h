#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace cyfrin::ui
{
class IconButton final : public juce::TextButton
{
public:
    enum class Icon
    {
        none, record, play, pause, stop, settings, video, videoOff, folder, panelLeft, spectrum, scope, tuner,
        chevronLeft, chevronRight
    };

    IconButton(const juce::String& label, Icon icon = Icon::none, bool showLabel = false);
    void setIcon(Icon icon);
    void setIconColour(juce::Colour colour);

private:
    void paintButton(juce::Graphics& graphics, bool highlighted, bool pressed) override;

    Icon icon = Icon::none;
    bool showLabel;
    juce::Colour iconColour, artworkColour = juce::Colours::black;
    std::unique_ptr<juce::Drawable> artwork;
};
} // namespace cyfrin::ui
