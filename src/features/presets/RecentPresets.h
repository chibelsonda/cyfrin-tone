#pragma once

#include "features/presets/PresetFiles.h"

#include <vector>

namespace cyfrin
{
class RecentPresets final
{
public:
    using Entry = PresetReference;
    static constexpr int capacity = 24;

    RecentPresets();
    explicit RecentPresets(juce::File indexFile);

    juce::Result read(std::vector<Entry>& entries) const;
    juce::Result remember(const Entry& entry) const;

private:
    juce::File indexFile;
};
} // namespace cyfrin
