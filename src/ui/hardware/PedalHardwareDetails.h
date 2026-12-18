#pragma once

#include <juce_graphics/juce_graphics.h>

namespace cyfrin::ui
{
/// Message-thread painting shared by fitted Studio controls and cable-free Gear previews.
/// The sprite is the manifest resource key. The clockwise angle is in radians from twelve o'clock.
/// Position is the normalized slider value for full-frame photographic strips.
void drawMountedDial(juce::Graphics&, juce::Rectangle<float>, const juce::String& sprite, float angle, float position);
/// Keep the washer stationary. Travel runs from 0 to 1. An overhead plunger recedes along the camera axis.
void drawPedalFootswitch(juce::Graphics&, juce::Rectangle<float>, float travel);
/// Paint the recessed lens with the bound bypass or hold state in the same projection as the switch.
void drawPedalLens(juce::Graphics&, juce::Rectangle<float>, bool lit);
/// Fit one of the two rendered detents on the same pivot.
void drawPedalLever(juce::Graphics&, juce::Rectangle<float>, bool up);
/// The cap is centred on the slider's current position in the machined slot.
void drawPedalFader(juce::Graphics&, juce::Rectangle<float>);
} // namespace cyfrin::ui
