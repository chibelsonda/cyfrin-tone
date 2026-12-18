#pragma once

#include "core/graph/Rack.h"
#include "features/cabinets/CabinetModel.h"
#include "ui/controls/StudioControl.h"
#include "ui/theme/StudioTheme.h"

#include <functional>

namespace cyfrin { class Processor; }

namespace cyfrin::ui
{
class CabinetMicPositionEditor;
/**
 * @brief Edits the selected cabinet slot and its microphone voicing.
 *
 * Dragging a modeled microphone maps the artwork position to a supported
 * voicing. The processor prepares the replacement impulse on its asset worker.
 */
class CabinetPanel final : public juce::Component
{
public:
    /// Bind the cabinet editor on the message thread. Its settings use flat UI dials
    /// separate from the cabinet and microphone artwork.
    explicit CabinetPanel(Processor& owner);
    ~CabinetPanel() override;
    /// Bind the panel to the cabinet effect and select the current microphone controls.
    void show(Slot slot);
    Slot currentSlot() const noexcept { return slot; }
    void setSelected(bool shouldHighlight);
    /// Read the selected cabinet's response and refresh the visible microphone controls.
    void refresh();
    /// Draw the floor and grounded cabinet in the preview, behind the microphone overlays.
    void paint(juce::Graphics& graphics) override;
    void resized() override;
    /// Close the placement callout when Studio hides the cabinet panel.
    void visibilityChanged() override;
    juce::MouseCursor getMouseCursor() override;
    /// Begin dragging a microphone when the pointer is over its interactive area.
    void mouseDown(const juce::MouseEvent& event) override;
    /// Translate the position in the fitted cabinet art to a microphone placement request.
    void mouseDrag(const juce::MouseEvent& event) override;
    /// Commit the fine lateral offset when a capsule is released inside the preview.
    void mouseUp(const juce::MouseEvent& event) override;

    std::function<void(Slot, juce::Component&)> onAssetMenu;

private:
    using Mic = CabinetMic;
    /// One lateral drag, projected on the cabinet artwork relative to the initial capsule position.
    struct MicDrag
    {
        Mic target;
        CabinetMicrophone microphone;
        CabinetMicAdjustment original, candidate;
        float grabX;
    };

    std::optional<CabinetMicrophone> shownPosition(Mic target) const noexcept;
    CabinetMicAdjustment shownAdjustment(Mic target) const noexcept;
    /// Fit the complete source image to its foot line. Drawing and microphone hit tests share this transform.
    juce::Rectangle<float> cabinetArtBounds() const;
    /// Project a positioned microphone onto the active cabinet artwork using the reference capsule scale.
    juce::Rectangle<float> microphoneArtBounds(CabinetMicrophone position, CabinetMicAdjustment adjustment) const;
    /// Return the hit bounds for a microphone capsule in panel coordinates.
    juce::Rectangle<float> capsuleBounds(CabinetMicrophone position, CabinetMicAdjustment adjustment = {}) const;
    std::optional<Mic> micAt(juce::Point<float> point) const;
    void refreshPositionControls();
    void selectPosition(Mic target, CabinetMicrophone previous, CabinetMicrophone next);
    /// Open the numeric placement editor for the active modeled mic.
    void openPositionEditor();

    Processor& processor;
    StudioControl lowCut, highCut, micBlend, micDelay, level, pan, roomMix;
    juce::Image image, microphoneImage, blendMicrophoneImage;
    HardwareArtwork cabinetArtwork, microphoneArtwork, blendMicrophoneArtwork;
    juce::Label status, distanceLabel;
    juce::TextButton enable { "Enabled" };
    juce::TextButton impulse { "IR" };
    juce::TextButton precisePosition { "Position" };
    juce::TextButton invertMic { juce::String::fromUTF8("Ø") };
    juce::ComboBox microphone, blendMicrophone;
    juce::ComboBox distance, positionTarget;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> enableLink, invertMicLink;
    juce::Rectangle<int> preview;
    Slot slot = Slot::count;
    CabinetModel shownModel = CabinetModel::foundry;
    CabinetMicrophone shownMicrophone = CabinetMicrophone::factory;
    std::optional<CabinetMicrophone> shownBlendMicrophone;
    CabinetMicAdjustment shownPrimaryAdjustment {}, shownSecondaryAdjustment {};
    std::optional<MicDrag> micDrag;
    Mic positionMic = Mic::first;
    bool loadingMic = false;
    bool showingCustom = false;
    bool selected = false;
    bool active = true;
    std::unique_ptr<CabinetMicPositionEditor> positionEditor;
    std::unique_ptr<juce::CallOutBox> positionPopup;
};
} // namespace cyfrin::ui
