#pragma once

#include "core/Preset.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace cyfrin { class Processor; }

namespace cyfrin::ui
{
class HardwareStage final : public juce::Component
{
public:
    explicit HardwareStage(Processor& processor);
    ~HardwareStage() override;

    void show(Effect effect);
    void setPrecision(bool showValues);
    void refresh();
    bool isActive(Effect effect) const noexcept;
    void resized() override;

private:
    class DeviceView;
    std::unique_ptr<DeviceView> pedal, amplifier;
};
} // namespace cyfrin::ui
