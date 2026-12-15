#pragma once

#include "features/presets/PresetFiles.h"

#include <vector>

namespace cyfrin
{
/// Bounded recently used rig index, persisted independently from the rig payload.
class RecentPresets final
{
public:
    using Entry = PresetReference;
    static constexpr int capacity = 24;

    RecentPresets();
    explicit RecentPresets(juce::File indexFile);

    /// Load the saved recent entries for the preset browser.
    juce::Result read(std::vector<Entry>& entries) const;
    /// Move an entry to the front and persist the updated bounded list.
    juce::Result remember(const Entry& entry) const;

private:
    juce::File indexFile;
};
} // namespace cyfrin
