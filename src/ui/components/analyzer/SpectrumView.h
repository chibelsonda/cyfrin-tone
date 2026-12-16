#pragma once

#include "features/analyzer/SpectrumAnalysis.h"
#include "ui/components/analyzer/SignalAnalysisView.h"

namespace cyfrin::ui
{
/// Plots spectrum data from analysis frames delivered to the message thread.
class SpectrumView final : public SignalAnalysisView
{
public:
    explicit SpectrumView(SignalCapture& capture);
    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    /// Update spectrum readings from the latest analysis frame.
    void signalChanged(Source source) override;
    bool shows(std::size_t source) const noexcept;
    void drawChart(juce::Graphics& graphics) const;
    void drawReadings(juce::Graphics& graphics) const;

    std::array<SpectrumAnalysis, 2> spectra;
    std::array<juce::TextButton, 3> mode { juce::TextButton { "Input" }, juce::TextButton { "Output" },
                                         juce::TextButton { "Compare" } };
    juce::Rectangle<int> title, chart, readings;
    std::size_t displayMode = 2;
};
} // namespace cyfrin::ui
