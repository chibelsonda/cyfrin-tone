#pragma once

#include "core/serialization/Wave.h"
#include "features/analyzer/ToneReference.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace cyfrin::ui
{
/// Lets the user select an audio file and analyze an explicitly selected passage.
class ToneMatchSourceView final : public juce::Component
{
public:
    /// Analyzed audio selection and its reference profile retained for a later match.
    struct AnalyzedPassage
    {
        std::shared_ptr<const Wave> audio;
        ToneReferenceProfile profile;
    };

    ToneMatchSourceView(juce::ThreadPool& jobs, bool& chooserOpen, juce::String name,
                        juce::String hint, juce::Colour waveformColour);
    void paint(juce::Graphics& graphics) override;
    void resized() override;
    bool hasAnalysis() const noexcept { return activity == Activity::ready && source && profile; }
    std::optional<AnalyzedPassage> analyzedPassage() const;
    std::function<void()> onAnalysisChanged;

private:
    struct Source
    {
        double duration() const { return static_cast<double>(audio.left.size()) / audio.rate; }
        Wave audio;
        std::vector<float> peaks;
    };
    enum class Activity { ready, choosing, working };

    void chooseFile();
    void importFile(const juce::File& path);
    /// Start offline analysis for the current selection.
    void analyzeSelection();
    void clearSource();
    /// Invalidate previous analysis when its source range changes.
    void selectionEdited();
    void finishAnalysis(std::optional<ToneReferenceProfile> result, const juce::String& error);
    void updateControls();
    void setStatus(const juce::String& text, bool error = false);
    std::optional<juce::Range<double>> selection() const;

    juce::ThreadPool& worker;
    bool& chooserOpen;
    const juce::String name, emptyHint;
    const juce::Colour waveformColour;
    juce::Label heading, fileName, metadata, startLabel, endLabel, status;
    juce::TextButton open { "Import audio" }, clear { "Clear" }, analyze { "Analyze" };
    juce::TextEditor start, end;
    juce::Rectangle<int> waveArea, reportArea;
    juce::File file;
    std::unique_ptr<juce::FileChooser> chooser;
    std::shared_ptr<const Source> source;
    std::optional<ToneReferenceProfile> profile;
    Activity activity = Activity::ready;
};
} // namespace cyfrin::ui
