#pragma once

#include "core/graph/Rack.h"
#include "features/effects/delay/DelayTiming.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>

namespace cyfrin
{
class Processor;
}

namespace cyfrin::ui
{
/// Displays the selected delay's free-time or synchronized timing controls.
class DelayTimingControls final : public juce::Component
{
public:
    /// Bind the selected slot's timing controls to their host parameters on the message thread.
    DelayTimingControls(Processor& processor, Slot slot, DelayTiming timing);

    int preferredWidth() const noexcept;
    /// Update time, sync, and division controls from the active effect slot.
    void refresh();
    void resized() override;

private:
    /// Display Crosswind's effective division without feeding back into host automation.
    void refreshCrosswindDivision();

    Processor& processor;
    juce::TextButton sync { "Sync" }, tap { "Tap" };
    juce::ComboBox division;
    juce::Label tempo;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> syncLink;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> divisionLink;
    std::unique_ptr<juce::ParameterAttachment> crosswindDivisionLink, dottedQuarterLink;
    int crosswindDivisionId = 1;
    bool dottedQuarter = false;
};
} // namespace cyfrin::ui
