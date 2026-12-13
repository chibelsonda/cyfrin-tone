#pragma once

#include <juce_core/juce_core.h>

#include <vector>

namespace cyfrin
{
class PresetFavorites final
{
public:
    PresetFavorites();
    explicit PresetFavorites(juce::File indexFile);

    juce::Result read(std::vector<juce::File>& files) const;
    juce::Result setFavorite(const juce::File& file, bool favorite) const;

private:
    juce::File indexFile;
};
} // namespace cyfrin
