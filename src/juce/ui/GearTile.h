#pragma once

#include "juce/ui/StudioDevices.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace cyfrin::ui
{
class GearTile final : public juce::Button
{
public:
    enum class Style { browser, chain };

    GearTile(const StudioDevice& device, Style styleIn);
    Effect effect() const noexcept { return deviceEffect; }
    void setActive(bool activeIn);
    void paintButton(juce::Graphics& graphics, bool hovered, bool pressed) override;

private:
    void drawPreview(juce::Graphics& graphics, juce::Rectangle<int> bounds) const;
    void drawStatus(juce::Graphics& graphics, juce::Rectangle<int> area) const;

    juce::Image image;
    juce::String description;
    Effect deviceEffect;
    Style style;
    bool active = true;
};
} // namespace cyfrin::ui
