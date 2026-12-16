#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace cyfrin::ui
{
using juce::Colour;
using juce::Graphics;
using juce::Rectangle;
using juce::String;

inline const Colour background(0xff141315), panel(0xff1d1b1c), raised(0xff292628), border(0xff3a3638);
inline const Colour recessed(0xff111012), copperEdge(0xff684c31), stageBackdrop(0xff1f1a17);
inline const Colour foreground(0xfff2ebe2), secondary(0xffb5aba1), muted(0xff928a84), accent(0xffe7ad68);
inline const Colour amberDark(0xff3b2c1e), inactive(0xff28272a), green(0xffa1b991);
inline constexpr float panelRadius = 3.0f, controlRadius = 2.0f;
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
/// Fill a workspace region with the shared surface color. Its owner places dividers at adjoining edges.
void drawPanel(Graphics& graphics, Rectangle<int> bounds);
void drawDivider(Graphics& graphics, float left, float right, float y);
/// Draw a shared vertical boundary at x in logical editor coordinates.
void drawVerticalDivider(Graphics& graphics, float x, float top, float bottom);
void drawOutline(Graphics& graphics, Rectangle<float> bounds, float radius, Colour colour,
                 float thickness = dividerThickness);
/// Paint an edge-to-edge toolbar or dock with a divider on the edge facing the workspace.
void drawChrome(Graphics& graphics, Rectangle<int> bounds, bool dividerAtTop);
/// Paint the photographic stage within the device's rectangular artwork region.
void drawHardwareBackdrop(Graphics& graphics, Rectangle<float> bounds);
void drawHardwareFocus(Graphics& graphics, Rectangle<float> bounds);
const juce::Image& appIcon();
juce::Image hardwareImage(const char* id);
const juce::var& hardwareManifest();
juce::var hardwareManifestEntry(const String& id);
juce::Image assembledHardwareImage(const char* id);

/// Cache one darkened hardware image while preserving the original silhouette and edge transparency.
class HardwareArtwork
{
public:
    /** Return the original image when enabled or the cached darker version when bypassed.
        The source is shared and remains immutable. Call on the message thread.
    */
    juce::Image forDisplay(const juce::Image& source, bool enabled);

private:
    juce::Image cachedSource, bypassed;
};

/// Return the shared theme for top-level Studio dialogs. Use only on the message thread.
juce::LookAndFeel& modalLook();

/// App-owned form with the Studio theme, including when opened inside a plug-in host.
class StudioAlertWindow final : public juce::AlertWindow
{
public:
    /// Create a form centered on its associated component. The caller supplies fields and modal ownership.
    StudioAlertWindow(const String& title, const String& message, juce::MessageBoxIconType icon,
                      juce::Component* associatedComponent);
};

/// Shared JUCE rendering for Studio chrome and controls, including keyboard focus and tooltips.
class StudioLook final : public juce::LookAndFeel_V4
{
public:
    StudioLook();
    /// Use the stable dialog theme for messages created through JUCE's alert helpers.
    juce::AlertWindow* createAlertWindow(const String& title, const String& message, const String& button1,
                                        const String& button2, const String& button3, juce::MessageBoxIconType icon,
                                        int buttonCount, juce::Component* associatedComponent) override;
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
