#pragma once

#include "features/tuner/PitchTuner.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace cyfrin::ui
{
class TunerView final : public juce::Component
{
public:
    explicit TunerView(PitchTuner& tuner);
    ~TunerView() override;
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
