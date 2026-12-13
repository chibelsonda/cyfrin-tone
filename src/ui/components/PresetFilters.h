#pragma once

#include "features/presets/UserPresets.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <span>

namespace cyfrin::ui
{
class PresetFilters final : public juce::Component
{
public:
    static constexpr int height = 48;

    PresetFilters();
    void setEntries(std::span<const UserPresets::Entry> entries);
    bool accepts(const PresetMetadata& metadata) const;
    void reset();
    void resized() override;

    std::function<void()> onChange;

private:
    juce::ComboBox category, tag;
    juce::StringArray categories, tags;
};
} // namespace cyfrin::ui
