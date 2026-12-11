#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <memory>

namespace cyfrin
{
class Processor;
}

namespace cyfrin::ui
{
class StudioToolbar final : public juce::Component
{
public:
    static constexpr int height = 56;

    explicit StudioToolbar(Processor& processor);
    ~StudioToolbar() override;

    int selectedPreset() const;
    void setPresetName(const juce::String& name);
    bool supportsFullscreen() const noexcept;
    void setFullscreen(bool enabled);
    void refresh();

    void paint(juce::Graphics& graphics) override;
    void resized() override;

    std::function<void(int)> onPresetSelect, onPresetStep;
    std::function<void(bool)> onPrecisionChange;
    std::function<void()> onFullscreenToggle;

private:
    class FullscreenButton;

    juce::ComboBox preset;
    juce::TextButton previous { juce::String::fromUTF8("‹") }, next { juce::String::fromUTF8("›") };
    juce::TextButton precision { "Parameters" }, bypass { "Bypass" };
    std::unique_ptr<FullscreenButton> fullscreen;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassLink;
};
} // namespace cyfrin::ui
