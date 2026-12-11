#pragma once

#include "juce/ui/StudioKnob.h"

namespace cyfrin { class Processor; }

namespace cyfrin::ui
{
class CabinetPanel final : public juce::Component
{
public:
    explicit CabinetPanel(Processor& owner);
    bool isActive() const noexcept;
    void setSelected(bool shouldHighlight);
    void refresh();
    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    Processor& processor;
    Knob lowCut, highCut;
    juce::Image image;
    juce::Label status;
    juce::TextButton enable { "Enabled" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> enableLink;
    juce::Rectangle<int> preview, lowBay, highBay;
    bool selected = false;
    bool active = true;
};
} // namespace cyfrin::ui
