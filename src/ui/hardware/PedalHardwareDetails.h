#pragma once

#include <juce_graphics/juce_graphics.h>

namespace cyfrin::ui
{
/// Draw the illustrated pedal's visible connection hardware at the fitted art scale.
void drawPedalConnections(juce::Graphics& graphics, juce::Rectangle<float> panel, float leftSocket, float axis);
/// Draw the panel footswitch with its current interaction state.
void drawPedalFootswitch(juce::Graphics& graphics, juce::Rectangle<float> footswitch, juce::Rectangle<float> indicator);
/// Draw the toggle collar in the mounted hardware style.
void drawPedalToggleCollar(juce::Graphics& graphics, juce::Rectangle<float> collar);
} // namespace cyfrin::ui
