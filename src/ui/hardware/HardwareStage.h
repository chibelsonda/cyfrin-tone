#pragma once

#include "core/graph/Rack.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace cyfrin { class Processor; }

namespace cyfrin::ui
{
class HardwareStage final : public juce::Component
{
public:
    explicit HardwareStage(Processor& processor);
    ~HardwareStage() override;

    void show(Slot slot);
    void setPrecision(bool showValues);
    void refresh();
    void paint(juce::Graphics& graphics) override;
    void resized() override;

    std::function<void(Slot, juce::Component&)> onAssetMenu;

private:
    class DeviceView;
    Processor& processor;
    std::array<std::unique_ptr<DeviceView>, slotCount> devices;
    DeviceView* selected = nullptr;
    bool precision = false;
};
} // namespace cyfrin::ui
