#pragma once

#include "features/tuner/PitchTuner.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace cyfrin::ui
{
/// Displays the latest pitch estimate and its deviation from the nearest note in cents.
class TunerView final : public juce::Component
{
public:
    explicit TunerView(PitchTuner& tuner);
    ~TunerView() override;
    /// Read the tuner snapshot and update the note and tuning indicator.
    void refresh();
    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    PitchTuner& tuner;
    juce::Label note, frequency, reference, cents, status;
    juce::Rectangle<int> scale;
    std::optional<float> deviation;
    bool analysing = false;
};
} // namespace cyfrin::ui
