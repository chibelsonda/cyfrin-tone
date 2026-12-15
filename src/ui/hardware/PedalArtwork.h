#pragma once

#include <juce_graphics/juce_graphics.h>

namespace cyfrin::ui
{
struct StudioDevice;

/// Select artwork for the full hardware stage or the cable-free catalog preview.
enum class PedalArtwork { panel, preview };

/// Render the device artwork for the requested presentation without attaching controls.
juce::Image renderPedalArtwork(const StudioDevice& device, PedalArtwork kind, int previewHeight = 192);
} // namespace cyfrin::ui
