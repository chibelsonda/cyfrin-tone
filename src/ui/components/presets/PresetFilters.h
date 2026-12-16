#pragma once

#include "features/presets/UserPresets.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <span>

namespace cyfrin::ui
{
/// Builds filter choices from metadata and tests preset rows against the current criteria.
class PresetFilters final : public juce::Component
{
public:
    static constexpr int height = 48;

    PresetFilters();
    /// Rebuild the available filters from preset metadata.
    void setEntries(std::span<const UserPresets::Entry> entries);
    /// Check whether a row's metadata meets the active filter criteria.
    bool accepts(const PresetMetadata& metadata) const;
    void reset();
    void resized() override;

    std::function<void()> onChange;

private:
    juce::ComboBox category, tag;
    juce::StringArray categories, tags;
};
} // namespace cyfrin::ui
