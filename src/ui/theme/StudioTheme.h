#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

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
/// Foot centres and support height in fractions of the complete transparent source image.
struct HardwareFootprint
{
    float leftFoot, rightFoot, base;
};

/// Paint the walnut floor behind the amp rack and cabinets, preserving the photograph's aspect ratio.
void drawHardwareBackdrop(Graphics& graphics, Rectangle<float> bounds);
/// Paint the ambient shadow and both points of contact underneath a fitted piece of equipment.
void drawHardwareShadow(Graphics&, Rectangle<float> art, HardwareFootprint footprint);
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

/// Message-thread form or alert with scrollable content and a fixed action bar.
class StudioAlertWindow final : public juce::AlertWindow, private juce::FocusChangeListener
{
public:
    /// Controls how a field may be paired in a two-column form.
    enum class FieldWidth { automatic, full };

    /// Create a dialog centered on its associated component. The caller supplies modal ownership.
    StudioAlertWindow(const String& title, const String& message, juce::MessageBoxIconType icon,
                      juce::Component* associatedComponent);
    /// Detach from desktop focus notifications before the controls are destroyed.
    ~StudioAlertWindow() override;
    /// Add a labeled single-line field with a vertically centered value.
    void addTextEditor(const String& name, const String& value, const String& label,
                       FieldWidth width = FieldWidth::automatic);
    /// Add a labeled chooser with the supplied values in their original order.
    void addComboBox(const String& name, const juce::StringArray& items, const String& label);
    /// Find a text field by its application ID.
    juce::TextEditor* getTextEditor(const String& name) const;
    /// Get the current text of a named field, or an empty string when absent.
    String getTextEditorContents(const String& name) const;
    /// Find a chooser by its application ID.
    juce::ComboBox* getComboBoxComponent(const String& name) const;
    /// Add an action with JUCE's modal result and shortcuts, then size the complete form.
    void addButton(const String& name, int result, const juce::KeyPress& shortcut = {},
                   const juce::KeyPress& alternateShortcut = {});
    /// Add a destructive confirmation with its original result and optional shortcut.
    void addDestructiveButton(const String& name, int result, const juce::KeyPress& shortcut = {});
    /// Open the form with keyboard focus in its first field when requested.
    void enterModalState(bool shouldTakeKeyboardFocus = true, juce::ModalComponentManager::Callback* callback = nullptr,
                         bool deleteWhenDismissed = false);

private:
    /// Own the visible label and native control for a field in the scrollable form.
    struct Field
    {
        juce::Label label;
        std::unique_ptr<juce::Component> control;
        FieldWidth width;
    };

    /// Register a labeled control in keyboard navigation order.
    void addField(std::unique_ptr<juce::Component> control, const String& label, FieldWidth width);
    /// Find a control without relying on JUCE's internal alert layout.
    juce::Component* findField(const String& name) const;
    /// Measure or position the message and fields in the available content width.
    int layoutContent(int width, bool apply);
    /// Refit the dialog if the associated display has changed since its controls were created.
    void visibilityChanged() override;
    /// Center the dialog and constrain its height to the available work area.
    void fitToDisplay();
    /// Lay out the scroll viewport and action rows within the current bounds.
    void resized() override;
    /// Reveal the focused field, including when keyboard focus moves between siblings.
    void globalFocusChanged(juce::Component* focused) override;
    /// Paint the heading, dividers, and warning indicator.
    void paint(juce::Graphics& graphics) override;
    /// Lay out actions in visual order and return their total height.
    int layoutActions(int width, bool apply);

    juce::Component::SafePointer<juce::Component> anchor;
    juce::Component form;
    juce::Viewport viewport;
    juce::Label messageLabel;
    std::vector<std::unique_ptr<Field>> fields;
    juce::Button* destructiveButton = nullptr;
    int footerTop = 0;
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
    /// Paint mounted hardware, flat settings dials or the default precision dial.
    void drawRotarySlider(Graphics& graphics, int x, int y, int width, int height, float position,
                          float startAngle, float endAngle, juce::Slider& slider) override;
    /// Fit the machined EQ cap to the current slider position, retaining the native travel and focus ring.
    void drawLinearSlider(Graphics& graphics, int x, int y, int width, int height, float position,
                          float minimum, float maximum, juce::Slider::SliderStyle style, juce::Slider& slider) override;
    int getSliderThumbRadius(juce::Slider& slider) override;

private:
    juce::Image knob;
};

inline int panelFaderHalfHeight(float width) noexcept
{
    return std::max(2, juce::roundToInt(width * 0.16f));
}
} // namespace cyfrin::ui
