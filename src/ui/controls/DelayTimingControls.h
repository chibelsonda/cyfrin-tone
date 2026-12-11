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
class DelayTimingControls final : public juce::Component
{
public:
    DelayTimingControls(Processor& processor, Slot slot, DelayTiming timing);

    int preferredWidth() const noexcept;
    void refresh();
    void resized() override;

private:
    Processor& processor;
    juce::TextButton sync { "Sync" }, tap { "Tap" };
    juce::ComboBox division;
    juce::Label tempo;
    double lastTap = 0;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> syncLink;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> divisionLink;
};
} // namespace cyfrin::ui
