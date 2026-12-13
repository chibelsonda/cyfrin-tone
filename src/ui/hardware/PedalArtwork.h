#pragma once

#include <juce_graphics/juce_graphics.h>

namespace cyfrin::ui
{
struct StudioDevice;

enum class PedalArtwork { panel, preview };

juce::Image renderPedalArtwork(const StudioDevice& device, PedalArtwork kind, int previewHeight = 192);
} // namespace cyfrin::ui
