#pragma once

#include "ui/controls/MidiSwitchMenu.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace cyfrin { class Processor; }

namespace cyfrin::ui
{
class AbyControls final : public juce::Component
{
public:
    explicit AbyControls(Processor& processor);
    AbyMode mode() const noexcept { return selected; }
    void paint(juce::Graphics& graphics) override;
    void resized() override;

    std::function<void(AbyMode)> onModeChange;

private:
    void showMode(AbyMode mode);

    std::array<MidiMenuButton, abyModes.size()> buttons;
    AbyMode selected = AbyMode::both;
    juce::ParameterAttachment attachment;
};
} // namespace cyfrin::ui
