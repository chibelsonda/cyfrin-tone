#pragma once

#include "features/analyzer/ToneRigRanking.h"
#include "ui/components/analyzer/ComparisonAudition.h"

namespace cyfrin::ui
{
/// Shows ranked rig suggestions and exposes the selected comparison for audition.
class ToneMatchRanking final : public juce::Component
{
public:
    using Preview = std::function<ComparisonAudition::Render(ToneRigCandidate)>;

    ToneMatchRanking(Processor& processor, juce::ThreadPool& worker);
    /// Present available candidates and initialize their selection.
    void showResult(ToneRigRanking result, ToneRigCandidate currentRig, Preview preview);
    /// Display that the measured rig no longer matches the current processor state.
    void showStale(const juce::String& error);
    void dismiss();
    void stopPlayback() { audition.stop(); }
    void paint(juce::Graphics& graphics) override;
    void resized() override;

    std::function<void(const ToneRigCandidate&)> onApply;
    std::function<void()> onBack;

private:
    void select(std::size_t index);

    std::array<juce::TextButton, 5> rows;
    juce::TextButton apply { "Apply amp and cab" }, back { "Back to files" };
    juce::Label message;
    ComparisonAudition audition;
    juce::Rectangle<int> panelBounds;
    juce::String baseline;
    ToneRigRanking result;
    ToneRigCandidate current {};
    Preview preview;
    std::size_t selected = 0;
    bool stale = false;
};
} // namespace cyfrin::ui
