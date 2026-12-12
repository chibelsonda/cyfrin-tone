#pragma once

#include "core/graph/Rack.h"
#include "features/cabinets/CabinetModel.h"
#include "ui/controls/StudioControl.h"

#include <functional>

namespace cyfrin { class Processor; }

namespace cyfrin::ui
{
class CabinetPanel final : public juce::Component
{
public:
    explicit CabinetPanel(Processor& owner);
    void show(Slot slot);
    Slot currentSlot() const noexcept { return slot; }
    void setSelected(bool shouldHighlight);
    void refresh();
    void paint(juce::Graphics& graphics) override;
    void resized() override;
    juce::MouseCursor getMouseCursor() override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;

    std::function<void(Slot, juce::Component&)> onAssetMenu;

private:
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
