#pragma once

#include "ui/components/tone-match/ToneMatchSourceView.h"
#include "ui/components/tone-match/ToneMatchReview.h"
#include "ui/components/tone-match/ToneMatchRanking.h"

#include <atomic>
#include <stop_token>

namespace cyfrin { class Processor; struct ReampRig; }

namespace cyfrin::ui
{
/// Coordinates source analysis, cue playback, and applying a reviewed calibration to the current rig.
class ToneMatchView final : public juce::Component, private juce::Timer
{
public:
    explicit ToneMatchView(Processor& processor);
    ~ToneMatchView() override;
    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    struct MatchRun
    {
        std::stop_source stop;
        std::atomic<unsigned> trial { 0 };
        bool ranking = false;
    };
    /// Start measurement from the prepared passages or cancel the in-flight measurement.
    void startOrCancel(bool findRig);
    /// Apply the reviewed controls when the processor still matches the measured rig.
    void applySuggestion(const ToneRigCandidate* candidate = nullptr);
    void showFiles();
    void updateControls();
    void setStatus(const juce::String& message, bool error = false);
    void timerCallback() override;
    void visibilityChanged() override;

    Processor& processor;
    juce::ThreadPool worker { 1 };
    bool chooserOpen = false;
    ToneMatchSourceView reference, dry;
    ToneMatchReview review;
    ToneMatchRanking ranking;
    juce::Label heading, guide;
    juce::TextButton calibrate { "Calibrate rig" }, rank { "Rank amp and cab" };
    std::shared_ptr<MatchRun> run;
    std::shared_ptr<const ReampRig> measured;
    Values settings {};
};
} // namespace cyfrin::ui
