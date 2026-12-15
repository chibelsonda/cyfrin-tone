#pragma once

#include "features/analyzer/ToneReference.h"
#include "ui/theme/StudioTheme.h"

#include <optional>
#include <span>

namespace cyfrin::ui
{
void drawToneMatchWaveform(Graphics& graphics, Rectangle<int> area, Colour colour,
                            std::span<const float> peaks, double duration,
                            std::optional<juce::Range<double>> selection);
/// Draw measured reference and comparison spectra for the review panel.
void drawToneMatchProfile(Graphics& graphics, Rectangle<int> area, const ToneReferenceProfile& profile);
} // namespace cyfrin::ui
