#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

namespace cyfrin::ui
{
class PresetLibrary final : public juce::Component
{
public:
    PresetLibrary();
    void setCurrent(const juce::String& name);
    void paint(juce::Graphics& graphics) override;
    void resized() override;

    std::function<void(int)> onSelect;
    std::function<void()> onSave;
    std::function<void()> onLoad;

private:
    void revealCurrent();

    juce::TextEditor search;
    juce::TextButton save { "Export preset" }, load { "Import preset" };
    juce::Component list;
    juce::Viewport scroller;
    std::vector<std::unique_ptr<juce::Button>> rows;
    bool emptyResult = false;
};
} // namespace cyfrin::ui
