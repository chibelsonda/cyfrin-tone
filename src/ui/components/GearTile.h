#pragma once

#include "ui/hardware/StudioDevices.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace cyfrin::ui
{
class GearTile final : public juce::Button
{
    static constexpr int chainArtworkPadding = 7, chainLabelMargin = 5, chainLabelHeight = 22;

public:
    enum class Style { browserList, browserGrid, chain };
    static constexpr float chainArtworkCentreOffset = (chainArtworkPadding - 2 * chainLabelMargin - chainLabelHeight) * 0.5f;

    GearTile(Slot slot, Style styleIn);
    Slot slot() const noexcept { return deviceSlot; }
    bool isActive() const noexcept { return active; }
    void setStyle(Style next);
    bool matchesSearch(const juce::StringArray& terms) const;
    void setActive(bool activeIn);
    void setInstalled(bool inChain);
    void setAmpModel(AmpModel model, bool custom = false);
    void setCabinetModel(CabinetModel model, bool custom = false);
    void setCatalogTile();
    void paintButton(juce::Graphics& graphics, bool hovered, bool pressed) override;

    std::function<void(const juce::MouseEvent&)> onDrag;
    std::function<void()> onMenu;

private:
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    bool keyPressed(const juce::KeyPress& key) override;
    void refreshDescription();
    void setDevice(const StudioDevice& device);
    void prepareArtwork();
    juce::Rectangle<int> chainLabelBounds() const;
    juce::Rectangle<float> chainArtworkBounds() const;
    void paintChainButton(juce::Graphics& graphics, bool hovered, bool pressed);
    void drawPreview(juce::Graphics& graphics, juce::Rectangle<int> bounds) const;
    void drawStatus(juce::Graphics& graphics, juce::Rectangle<int> area) const;

    juce::Image image;
    const char* assetId;
    juce::String description;
    Slot deviceSlot;
    Style style;
    bool catalogTile = false;
    bool active = true;
    bool installed = true;
};
} // namespace cyfrin::ui
