#pragma once

#include "features/presets/PresetFiles.h"

#include <vector>

namespace cyfrin
{
/// Filesystem index of user favorites referencing factory or local rig presets.
class PresetFavorites final
{
public:
    PresetFavorites();
    explicit PresetFavorites(juce::File indexFile);

    /// Load the saved favorite references into the destination list.
    juce::Result read(std::vector<PresetReference>& entries) const;
    /// Add or remove a reference and persist the updated favorites.
    juce::Result setFavorite(const PresetReference& entry, bool favorite) const;

private:
    juce::File indexFile;
};
} // namespace cyfrin
