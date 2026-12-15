#pragma once

#include "core/graph/Rack.h"
#include "features/cabinets/CabinetModel.h"
#include "ui/controls/StudioControl.h"

#include <functional>

namespace cyfrin { class Processor; }

namespace cyfrin::ui
{
/**
 * @brief Edits the selected cabinet slot and its microphone voicing.
 *
 * Dragging a modeled microphone maps the artwork position to a supported
 * voicing. The processor prepares the replacement impulse on its asset worker.
 */
class CabinetPanel final : public juce::Component
{
public:
    explicit CabinetPanel(Processor& owner);
    /// Bind the panel to the cabinet effect and select the current microphone controls.
    void show(Slot slot);
    Slot currentSlot() const noexcept { return slot; }
    void setSelected(bool shouldHighlight);
    /// Read the selected cabinet's response and refresh the visible microphone controls.
    void refresh();
    void paint(juce::Graphics& graphics) override;
    void resized() override;
    juce::MouseCursor getMouseCursor() override;
    /// Begin dragging a microphone when the pointer is over its interactive area.
    void mouseDown(const juce::MouseEvent& event) override;
    /// Translate the position in the fitted cabinet art to a microphone placement request.
    void mouseDrag(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;

    std::function<void(Slot, juce::Component&)> onAssetMenu;

private:
    /// Identifies the primary or blend microphone in the cabinet view.
    enum class Mic { first, second };
    struct MicDrag
    {
        Mic target;
        CabinetMicrophone original, candidate;
        float grabOffset;
    };

    std::optional<CabinetMicrophone> shownPosition(Mic target) const noexcept;
    juce::Rectangle<float> previewDestination() const;
    juce::Rectangle<float> cabinetArtBounds() const;
    juce::Rectangle<float> microphoneArtBounds(CabinetMicrophone position) const;
    /// Return the hit bounds for a microphone capsule in panel coordinates.
    juce::Rectangle<float> capsuleBounds(CabinetMicrophone position) const;
    std::optional<Mic> micAt(juce::Point<float> point) const;
    void refreshPositionControls();
    void selectPosition(Mic target, CabinetMicrophone previous, CabinetMicrophone next);

    Processor& processor;
    StudioControl lowCut, highCut, micBlend, micDelay, level, pan;
    juce::Image image, microphoneImage, blendMicrophoneImage;
    juce::Label status, distanceLabel;
    juce::TextButton enable { "Enabled" };
    juce::TextButton impulse { "IR" };
    juce::TextButton invertMic { juce::String::fromUTF8("Ø") };
    juce::ComboBox microphone, blendMicrophone;
    juce::ComboBox distance, positionTarget;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> enableLink, invertMicLink;
    juce::Rectangle<int> preview;
    Slot slot = Slot::count;
    CabinetModel shownModel = CabinetModel::foundry;
    CabinetMicrophone shownMicrophone = CabinetMicrophone::factory;
    std::optional<CabinetMicrophone> shownBlendMicrophone;
    std::optional<MicDrag> micDrag;
    Mic positionMic = Mic::first;
    bool loadingMic = false;
    bool showingCustom = false;
    bool selected = false;
    bool active = true;
};
} // namespace cyfrin::ui
