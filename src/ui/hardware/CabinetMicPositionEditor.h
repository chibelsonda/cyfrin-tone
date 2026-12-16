#pragma once

#include "features/cabinets/CabinetGeometry.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace cyfrin::ui
{
/// Edits one cabinet mic's offsets as a single background IR update.
class CabinetMicPositionEditor final : public juce::Component
{
public:
    /// Initialize the display from the selected factory position and its offsets.
    CabinetMicPositionEditor(CabinetModel model, CabinetMicrophone microphone, CabinetMicAdjustment adjustment);
    /// Arrange the visible numeric fields and apply or reset controls inside the callout.
    void resized() override;

    std::function<void(CabinetMicAdjustment)> onApply;

private:
    struct Field
    {
        juce::Label label;
        juce::Slider slider;
    };
    /// Configure a numeric field in the displayed units and register its accessible label.
    void addField(Field& field, const char* name, double minimum, double maximum, double step,
                  const juce::String& suffix, double value);

    Field lateral, distance, angle;
    juce::TextButton reset { "Reset" }, apply { "Apply" };
    int nominalDepthMm = 0;
};
} // namespace cyfrin::ui
