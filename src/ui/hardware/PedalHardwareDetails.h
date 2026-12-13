#pragma once

#include <juce_graphics/juce_graphics.h>

namespace cyfrin::ui
{
void drawPedalConnections(juce::Graphics& graphics, juce::Rectangle<float> panel, float leftSocket, float axis);
void drawPedalFootswitch(juce::Graphics& graphics, juce::Rectangle<float> footswitch, juce::Rectangle<float> indicator);
void drawPedalToggleCollar(juce::Graphics& graphics, juce::Rectangle<float> collar);
} // namespace cyfrin::ui
