#pragma once

#include "core/dsp/ButterworthFilter.h"
#include "core/dsp/PeakingFilter.h"
#include "core/dsp/WahResonator.h"
#include "core/dsp/ResonantStage.h"
#include "features/effects/filters/AcousticSimulator.h"
#include "features/effects/filters/GraphicEqBank.h"
#include "features/effects/filters/ToneStackEqualizer.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <atomic>
#include <span>
#include <variant>
#include <vector>

namespace cyfrin { class Processor; enum class Slot : unsigned; }

namespace cyfrin::ui
{
/// Message-thread graph of the selected effect's modeled frequency response.
class EqResponse final : public juce::Component
{
public:
    struct Axis { double low, high; int minimum, maximum; };

    EqResponse(Processor& processor, Slot slot);
    EqResponse(Processor& processor, Slot slot, std::span<const GraphicEqBand> bands, float q, Axis axis);
    /// Refresh the sampled response from the current effect settings.
    void update(double sampleRate, bool enabled);
    bool available(Param parameter) const noexcept;
    void paint(juce::Graphics& graphics) override;

private:
    struct Band
    {
        GraphicEqBand definition;
        const std::atomic<float>* value;
        float gain = 0.0f;
        PeakingStage::Response response {};
    };

    struct Graphic
    {
        std::vector<Band> bands;
        float q;
    };

    struct Parametric
    {
        const std::atomic<float>* frequencyParameter;
        const std::atomic<float>* gainParameter;
        const std::atomic<float>* qParameter;
        float frequency = 0.0f, gain = 0.0f, q = 0.0f;
        PeakingFilter::Coefficients coefficients { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    };

    struct PassFilter
    {
        const std::atomic<float>* cutoffParameter;
        const std::atomic<float>* slopeParameter;
        PassBand pass;
        float cutoff = 0.0f;
        bool steep = false;
        ButterworthResponse response {};
    };

    struct WahSweep
    {
        const std::atomic<float>* positionParameter;
        float position = -1;
        WahResponse response {};
    };

    struct Resonant
    {
        const std::atomic<float>* liveCutoff;
        const std::atomic<float>* cutoffParameter;
        const std::atomic<float>* resonanceParameter;
        const std::atomic<float>* modeParameter;
        const std::atomic<float>* mixParameter;
        float cutoff = 0.0f, resonance = 0.0f, mix = 100.0f;
        ResonantMode mode = ResonantMode::lowPass;
        ResonantResponse response {};
    };

    struct Acoustic
    {
        const std::atomic<float>* body;
        const std::atomic<float>* air;
        const std::atomic<float>* mix;
        const std::atomic<float>* voice;
        AcousticSimulator::Controls settings {};
        AcousticSimulator::Response response {};
    };

    struct ToneStack
    {
        const std::atomic<float>* bass;
        const std::atomic<float>* middle;
        const std::atomic<float>* treble;
        ToneStackEqualizer::Controls settings {};
        ToneStackEqualizer::Response response {};
    };

    /// Update the drawing settings used to map the response to graph coordinates.
    void setPlotProperties();
    std::variant<Graphic, Parametric, PassFilter, WahSweep, Resonant, Acoustic, ToneStack> model;
    Axis axis;
    double rate = 48000.0;
    bool active = true;
};
} // namespace cyfrin::ui
