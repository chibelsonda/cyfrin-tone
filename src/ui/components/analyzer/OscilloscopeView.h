#pragma once

#include "features/analyzer/Oscilloscope.h"
#include "ui/components/analyzer/SignalAnalysisView.h"

namespace cyfrin::ui
{
/// Draws a time-domain view of copied audio frames on the message thread.
class OscilloscopeView final : public SignalAnalysisView
{
public:
    explicit OscilloscopeView(SignalCapture& capture);
    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    void drawChart(juce::Graphics& graphics, const ScopeWindow& window, float range, float duration) const;
    void drawReadings(juce::Graphics& graphics, const ScopeWindow& window) const;

    juce::TextButton input { "Input" }, output { "Output" }, freeze { "Freeze" };
    juce::ComboBox timebase, level;
    juce::Rectangle<int> title, timeLabel, levelLabel, chart, readings;
};
} // namespace cyfrin::ui
