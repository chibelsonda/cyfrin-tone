#pragma once

#include "features/presets/PresetFiles.h"

#include <vector>

namespace cyfrin
{
class PresetFavorites final
{
public:
    PresetFavorites();
    explicit PresetFavorites(juce::File indexFile);

    juce::Result read(std::vector<PresetReference>& entries) const;
    juce::Result setFavorite(const PresetReference& entry, bool favorite) const;

private:
    juce::File indexFile;
};
} // namespace cyfrin
