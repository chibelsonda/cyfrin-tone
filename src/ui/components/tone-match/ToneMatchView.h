#pragma once

#include "ui/components/tone-match/ToneMatchSourceView.h"
#include "ui/components/tone-match/ToneMatchReview.h"

namespace cyfrin { class Processor; }

namespace cyfrin::ui
{
class ToneMatchView final : public juce::Component, private juce::Timer
{
public:
    explicit ToneMatchView(Processor& processor);
    ~ToneMatchView() override;
    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    struct CalibrationRun;
    struct Suggestion;
    void startOrCancel();
    void applySuggestion();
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
    juce::Label heading, guide;
    juce::TextButton calibrate { "Calibrate rig" };
    std::shared_ptr<CalibrationRun> run;
    std::shared_ptr<const Suggestion> suggestion;
};
} // namespace cyfrin::ui
