#pragma once

#include "ui/hardware/StudioDevices.h"
#include "ui/theme/StudioTheme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace cyfrin::ui
{
/// Interactive gear artwork for the catalog or signal chain, with selection and bypass feedback.
class GearTile final : public juce::Button
{
    static constexpr int chainArtworkPadding = 7, chainLabelMargin = 5, chainLabelHeight = 22;

public:
    /// Controls how the tile paints and handles interaction in its owning view.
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
    /// Update the hardware represented by the tile and refresh its description and preview.
    void setDevice(const StudioDevice& device);
    /// Prepare the device's preview for the tile's current size and presentation.
    void prepareArtwork();
    juce::Rectangle<int> chainLabelBounds() const;
    juce::Rectangle<float> chainArtworkBounds() const;
    /// Draw the signal-chain variant with hardware art and status label.
    void paintChainButton(juce::Graphics& graphics, bool hovered, bool pressed);
    /// Draw the gear image with its original silhouette, dimming installed hardware during bypass.
    void drawPreview(juce::Graphics& graphics, juce::Rectangle<int> bounds);
    void drawStatus(juce::Graphics& graphics, juce::Rectangle<int> area) const;

    juce::Image image;
    HardwareArtwork artwork;
    const char* assetId;
    juce::String description;
    Slot deviceSlot;
    Style style;
    bool catalogTile = false;
    bool active = true;
    bool installed = true;
};
} // namespace cyfrin::ui
