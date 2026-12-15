#pragma once

#include "ui/controls/MidiSwitchMenu.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace cyfrin { class Processor; }

namespace cyfrin::ui
{
/// Small control surface for selecting the active parallel routing mode.
class AbyControls final : public juce::Component
{
public:
    explicit AbyControls(Processor& processor);
    AbyMode mode() const noexcept { return selected; }
    void paint(juce::Graphics& graphics) override;
    void resized() override;

    std::function<void(AbyMode)> onModeChange;

private:
    /// Display the selected A/B/Y mode on the control row.
    void showMode(AbyMode mode);

    std::array<MidiMenuButton, abyModes.size()> buttons;
    AbyMode selected = AbyMode::both;
    juce::ParameterAttachment attachment;
};
} // namespace cyfrin::ui
