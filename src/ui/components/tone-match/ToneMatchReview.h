#pragma once

#include "features/analyzer/ToneCalibration.h"
#include "ui/components/analyzer/ComparisonAudition.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace cyfrin::ui
{
/// Shows the measurements and controls for reviewing a proposed tone adjustment.
class ToneMatchReview final : public juce::Component
{
public:
    ToneMatchReview(Processor& processor, juce::ThreadPool& worker);
    void showResult(const juce::String& rigName, const Values& startingValues, const ToneCalibration& result,
                    ComparisonAudition::Render render);
    void showStale(const juce::String& text);
    void dismiss() { audition.clear(); }
    void stopPlayback() { audition.stop(); }
    void paint(juce::Graphics& graphics) override;
    void resized() override;
    std::function<void()> onApply, onBack;

private:
    struct Change
    {
        Param control;
        float current, suggested;
    };
    juce::TextButton apply { "Apply changes" }, back { "Back to files" };
    juce::Label message;
    ComparisonAudition audition;
    juce::Rectangle<int> panelBounds;
    juce::String rig, spectral, level;
    std::vector<Change> changes;
};
} // namespace cyfrin::ui
