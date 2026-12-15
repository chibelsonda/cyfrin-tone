#pragma once

#include "ui/controls/MidiSwitchMenu.h"

namespace cyfrin::ui
{
/// Large live workspace control with footswitch-style feedback and MIDI assignment access.
class LivePerformanceButton final : public MidiMenuButton
{
public:
    explicit LivePerformanceButton(bool isPreset = false);

    void update(const juce::String& title, const juce::String& description, bool active, juce::String details = {});
    void addEditAction(const juce::String& title, std::function<void(juce::Component&)> open);

private:
    void paintButton(juce::Graphics& graphics, bool highlighted, bool down) override;
    void resized() override;

    const bool preset;
    juce::String subtitle;
    juce::TextButton edit { juce::String::fromUTF8("…") };
};
} // namespace cyfrin::ui
