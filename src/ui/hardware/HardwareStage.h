#pragma once

#include "core/graph/Rack.h"
#include "ui/theme/StudioTheme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace cyfrin { class Processor; }

namespace cyfrin::ui
{
/**
 * @brief Presents the selected rack slot as interactive hardware.
 *
 * Each cached device view owns the parameter attachments for its slot. Mounted
 * positions are read from the manifest and mapped to the image bounds during
 * layout. The numeric controls share those same processor parameters.
 */
class HardwareStage final : public juce::Component
{
public:
    explicit HardwareStage(Processor& processor);
    ~HardwareStage() override;

    /// Select the device shown by the stage and bind its controls to the active rack slot.
    void show(Slot slot);
    /// Update the selected stage from controller values and asset state.
    void refresh();
    void paint(juce::Graphics& graphics) override;
    /// Fit the hardware art to the stage and position controls relative to its fitted bounds.
    void resized() override;

    std::function<void(Slot, juce::Component&)> onAssetMenu;

private:
    class DeviceView;
    /// Toggle named parameter controls for the currently selected hardware stage.
    void setPrecision(bool showValues);
    Processor& processor;
    HardwareArtwork artwork;
    std::array<std::unique_ptr<DeviceView>, slotCount> devices;
    DeviceView* selected = nullptr;
    bool precision = false;
};
} // namespace cyfrin::ui
