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

    std::function<void(Slot, juce::Component&)> onAssetMenu;

private:
    Processor& processor;
    StudioControl lowCut, highCut;
    juce::Image image;
    juce::Label status;
    juce::TextButton enable { "Enabled" };
    juce::TextButton impulse { "IR" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> enableLink;
    juce::Rectangle<int> preview, lowBay, highBay;
    Slot slot = Slot::count;
    CabinetModel shownModel = CabinetModel::foundry;
    bool showingCustom = false;
    bool selected = false;
    bool active = true;
};
} // namespace cyfrin::ui
