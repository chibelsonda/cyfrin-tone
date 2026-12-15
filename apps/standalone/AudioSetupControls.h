#pragma once

#include "ui/controls/StudioControl.h"

namespace cyfrin
{
class Processor;

/// Standalone controls for input gain and monitoring. Reads diagnostics on the message thread and applies accepted changes to the processor.
class AudioSetupControls final : public juce::Component
{
public:
    static constexpr int panelHeight = 86;

    explicit AudioSetupControls(Processor* processor);
    /// Refresh displayed monitoring controls from the processor.
    void refreshMonitoring();
    void resized() override;

private:
    Processor* const processor;
    ui::StudioControl inputTrim, outputLevel;
    juce::Label monitoringLabel;
    juce::ToggleButton monitoring { "Mute app playback" };
};
} // namespace cyfrin
