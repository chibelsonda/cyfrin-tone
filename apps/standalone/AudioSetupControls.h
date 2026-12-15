#pragma once

#include "apps/standalone/InputGainCalibration.h"
#include "ui/controls/StudioControl.h"

#include <functional>
#include <optional>

namespace cyfrin
{
class Processor;

/// Standalone controls for input gain and monitoring. Reads diagnostics on the message thread and applies accepted changes to the processor.
class AudioSetupControls final : public juce::Component
{
public:
    static constexpr int panelHeight = 182;

    explicit AudioSetupControls(Processor* processor);
    /// Refresh displayed monitoring controls from the processor.
    void refreshMonitoring();
    /// Display the latest measurement reading and whether calibration can start.
    void refreshCalibration(InputGainCalibration::Reading reading, bool canMeasure);
    /// Apply the suggested trim as an absolute rig input gain in dB through the host parameter.
    void applyCalibration(InputGainCalibration::Reading reading);
    void resized() override;
    std::function<void()> onMeasureInput, onApplyTrim;

private:
    /// Return a step-aligned trim in dB for a completed reading, if the target lies within the control range.
    std::optional<float> suggestedTrim(InputGainCalibration::Reading reading) const;

    Processor* const processor;
    ui::StudioControl inputTrim, outputLevel;
    juce::Label monitoringLabel;
    juce::ToggleButton monitoring { "Mute app playback" };
    juce::Label calibrationHelp, calibrationStatus;
    juce::TextButton measureInput { "Measure input" }, applyTrim { "Apply trim" };
};
} // namespace cyfrin
