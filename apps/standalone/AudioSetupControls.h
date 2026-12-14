#pragma once

#include "ui/controls/StudioControl.h"

namespace cyfrin
{
class Processor;

class AudioSetupControls final : public juce::Component
{
public:
    static constexpr int panelHeight = 86;

    explicit AudioSetupControls(Processor* processor);
    void refreshMonitoring();
    void resized() override;

private:
    Processor* const processor;
    ui::StudioControl inputTrim, outputLevel;
    juce::Label monitoringLabel;
    juce::ToggleButton monitoring { "Mute app playback" };
};
} // namespace cyfrin
