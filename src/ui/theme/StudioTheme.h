#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace cyfrin::ui
{
using juce::Colour;
using juce::Graphics;
using juce::Rectangle;
using juce::String;

inline const Colour background(0xff0d0d0f), panel(0xff151517), raised(0xff222124), border(0xff343137);
inline const Colour recessed(0xff101012), copperEdge(0xff684c31), stageGlow(0xff32261c);
inline const Colour foreground(0xfff2ebe2), secondary(0xffb5aba1), muted(0xff928a84), accent(0xffe7ad68);
inline const Colour amberDark(0xff3b2c1e), inactive(0xff28272a), green(0xffa1b991);

juce::Font font(float height, bool emphasized = false);
void drawText(Graphics& graphics, String content, Rectangle<int> bounds, float size,
              Colour colour, int justification = juce::Justification::centredLeft, bool emphasized = false);
void drawPanel(Graphics& graphics, Rectangle<int> bounds);
void drawChrome(Graphics& graphics, Rectangle<int> bounds);
juce::Image hardwareImage(const char* id);

class StudioLook final : public juce::LookAndFeel_V4
{
public:
    StudioLook();
    void drawButtonBackground(Graphics& graphics, juce::Button& button, const Colour& colour,
                              bool highlighted, bool down) override;
    juce::Font getTextButtonFont(juce::TextButton&, int) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Label* createSliderTextBox(juce::Slider&) override;
    void drawRotarySlider(Graphics& graphics, int x, int y, int width, int height, float position,
                          float startAngle, float endAngle, juce::Slider& slider) override;
    void drawLinearSlider(Graphics& graphics, int x, int y, int width, int height, float position,
                          float minimum, float maximum, juce::Slider::SliderStyle style, juce::Slider& slider) override;
    int getSliderThumbRadius(juce::Slider& slider) override;

private:
    juce::Image knob, wahTreadle;
};

inline int panelFaderHalfHeight(float width) noexcept
{
    return std::max(2, juce::roundToInt(width * 0.16f));
}
} // namespace cyfrin::ui
