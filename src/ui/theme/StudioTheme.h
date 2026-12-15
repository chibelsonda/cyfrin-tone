#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace cyfrin::ui
{
using juce::Colour;
using juce::Graphics;
using juce::Rectangle;
using juce::String;

inline const Colour background(0xff0f0e10), panel(0xff171617), raised(0xff211f21), border(0xff302d31);
inline const Colour recessed(0xff121214), copperEdge(0xff684c31), stageBackdrop(0xff1f1a17);
inline const Colour foreground(0xfff2ebe2), secondary(0xffb5aba1), muted(0xff928a84), accent(0xffe7ad68);
inline const Colour amberDark(0xff3b2c1e), inactive(0xff28272a), green(0xffa1b991);
inline constexpr float panelRadius = 5.0f, controlRadius = 4.0f;
inline constexpr float dividerThickness = 0.55f, focusThickness = 1.0f;
inline constexpr int desktopButtonHeight = 32, compactButtonHeight = 28;
inline constexpr int iconSize = 16, iconButtonWidth = 36;

juce::Font font(float height, bool emphasized = false);
void centreTextInput(juce::TextEditor& editor, int leftIndent = 4,
                     juce::Justification alignment = juce::Justification::centredLeft);
void addTextInput(juce::AlertWindow& dialog, const String& name, const String& value, const String& label);
void centreEditableLabel(juce::Label& label);
void drawText(Graphics& graphics, String content, Rectangle<int> bounds, float size,
              Colour colour, int justification = juce::Justification::centredLeft, bool emphasized = false);
void drawPanel(Graphics& graphics, Rectangle<int> bounds);
void drawDivider(Graphics& graphics, float left, float right, float y);
void drawOutline(Graphics& graphics, Rectangle<float> bounds, float radius, Colour colour,
                 float thickness = dividerThickness);
void drawChrome(Graphics& graphics, Rectangle<int> bounds, bool dividerAtTop);
void drawHardwareBackdrop(Graphics& graphics, Rectangle<float> bounds);
void drawHardwareFocus(Graphics& graphics, Rectangle<float> bounds);
const juce::Image& appIcon();
juce::Image hardwareImage(const char* id);
const juce::var& hardwareManifest();
juce::var hardwareManifestEntry(const String& id);
juce::Image assembledHardwareImage(const char* id);

/// Shared JUCE rendering for Studio chrome and controls, including keyboard focus and tooltips.
class StudioLook final : public juce::LookAndFeel_V4
{
public:
    StudioLook();
    void drawButtonBackground(Graphics& graphics, juce::Button& button, const Colour& colour,
                              bool highlighted, bool down) override;
    void drawComboBox(Graphics& graphics, int width, int height, bool pressed, int buttonX, int buttonY,
                      int buttonWidth, int buttonHeight, juce::ComboBox& box) override;
    void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override;
    void drawTextEditorOutline(Graphics& graphics, int width, int height, juce::TextEditor& editor) override;
    void drawPopupMenuBackground(Graphics& graphics, int width, int height) override;
    Rectangle<int> getTooltipBounds(const String& text, juce::Point<int> cursor, Rectangle<int> parentArea) override;
    void drawTooltip(Graphics& graphics, const String& text, int width, int height) override;
    void drawCallOutBoxBackground(juce::CallOutBox&, Graphics& graphics, const juce::Path& outline, juce::Image&) override;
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
    juce::Image knob, brassKnob;
};

inline int panelFaderHalfHeight(float width) noexcept
{
    return std::max(2, juce::roundToInt(width * 0.16f));
}
} // namespace cyfrin::ui
