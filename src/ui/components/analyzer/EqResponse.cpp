#include "ui/components/analyzer/EqResponse.h"

#include "apps/plugin/Processor.h"
#include "ui/theme/StudioTheme.h"

#include <cmath>

namespace cyfrin::ui
{
namespace
{
const std::atomic<float>* rawSetting(Processor& processor, Slot slot, Param param)
{
    return processor.automation().getRawParameterValue(Processor::parameterId(slot, param));
}

String frequencyLabel(double frequency, bool units)
{
    if (frequency < 1000.0)
        return String(static_cast<int>(std::lround(frequency))) + (units ? " Hz" : "");
    return String(frequency * 0.001, units ? 3 : 2).trimCharactersAtEnd("0").trimCharactersAtEnd(".")
           + (units ? " kHz" : "k");
}
}

EqResponse::EqResponse(Processor& processor, Slot slot)
    : model(Graphic {}), axis { 45.0, 20000.0, -18, 18 }
{
    const auto effect = effectOf(slot);
    const auto highPass = effect == Effect::highPass;
    if (highPass || effect == Effect::lowPass)
    {
        model = PassFilter { rawSetting(processor, slot, highPass ? Param::highPassCutoff : Param::lowPassCutoff),
                             rawSetting(processor, slot, highPass ? Param::highPassSlope : Param::lowPassSlope),
                             highPass ? PassBand::high : PassBand::low };
        axis = { 10.0, 20000.0, -60, 0 };
    }
    else if (effect == Effect::wah || effect == Effect::autoWah)
    {
        const auto* position = effect == Effect::wah ? rawSetting(processor, slot, Param::wahPosition)
                                                     : &processor.autoWahPosition(slot);
        model = WahSweep { position };
        axis = { 50.0, 10000.0, -36, 12 };
    }
    else if (effect == Effect::envelopeFilter)
    {
        model = Resonant { &processor.envelopeFilterCutoff(slot), rawSetting(processor, slot, Param::envelopeFilterCutoff),
                           rawSetting(processor, slot, Param::envelopeFilterResonance),
                           rawSetting(processor, slot, Param::envelopeFilterMode), nullptr };
        axis = { 25.0, 20000.0, -36, 12 };
    }
    else if (effect == Effect::resonantFilter)
    {
        model = Resonant { nullptr, rawSetting(processor, slot, Param::resonantFilterFrequency),
                           rawSetting(processor, slot, Param::resonantFilterResonance),
                           rawSetting(processor, slot, Param::resonantFilterMode),
                           rawSetting(processor, slot, Param::resonantFilterMix) };
        axis = { 25.0, 20000.0, -48, 16 };
    }
    else if (effect == Effect::acousticSimulator)
    {
        model = Acoustic { rawSetting(processor, slot, Param::acousticSimulatorBody),
                           rawSetting(processor, slot, Param::acousticSimulatorAir),
                           rawSetting(processor, slot, Param::acousticSimulatorMix),
                           rawSetting(processor, slot, Param::acousticSimulatorVoice) };
        axis = { 25.0, 20000.0, -24, 8 };
    }
    else if (effect == Effect::toneStackEq)
    {
        model = ToneStack { rawSetting(processor, slot, Param::toneStackBass),
                            rawSetting(processor, slot, Param::toneStackMiddle),
                            rawSetting(processor, slot, Param::toneStackTreble),
                            {}, ToneStackEqualizer::response(rate, {}) };
        axis = { 30.0, 16000.0, -16, 16 };
    }
    else
    {
        model = Parametric { rawSetting(processor, slot, Param::eqFrequency), rawSetting(processor, slot, Param::eqGain),
                             rawSetting(processor, slot, Param::eqQ) };
    }
    setPlotProperties();
}

EqResponse::EqResponse(Processor& processor, Slot slot, std::span<const GraphicEqBand> layout,
                       float quality, Axis axes)
    : model(Graphic { {}, quality }), axis(axes)
{
    setPlotProperties();
    auto& bands = std::get<Graphic>(model).bands;
    bands.reserve(layout.size());
    for (const auto definition : layout)
        bands.push_back({ definition, rawSetting(processor, slot, definition.parameter) });
}

void EqResponse::setPlotProperties()
{
    setTitle("Equalizer frequency response");
    setInterceptsMouseClicks(false, false);
}

void EqResponse::update(double sampleRate, bool enabled)
{
    const auto displayRate = sampleRate >= 22050 && sampleRate <= 192000 ? sampleRate : 48000.0;
    const auto rateChanged = rate != displayRate;
    auto repaintNeeded = rateChanged || active != enabled;
    if (auto* parametric = std::get_if<Parametric>(&model))
    {
        const auto frequency = parametric->frequencyParameter->load(std::memory_order_relaxed);
        const auto gain = parametric->gainParameter->load(std::memory_order_relaxed);
        const auto q = parametric->qParameter->load(std::memory_order_relaxed);
        if (rateChanged || parametric->frequency != frequency || parametric->gain != gain || parametric->q != q)
        {
            parametric->frequency = frequency;
            parametric->gain = gain;
            parametric->q = q;
            parametric->coefficients = PeakingFilter::design(displayRate, frequency, q, gain);
            repaintNeeded = true;
        }
    }
    else if (auto* passFilter = std::get_if<PassFilter>(&model))
    {
        const auto cutoff = passFilter->cutoffParameter->load(std::memory_order_relaxed);
        const auto steep = passFilter->slopeParameter->load(std::memory_order_relaxed) > 0.5f;
        if (rateChanged || passFilter->cutoff != cutoff || passFilter->steep != steep)
        {
            passFilter->cutoff = cutoff;
            passFilter->steep = steep;
            passFilter->response = ButterworthResponse::design(displayRate, cutoff, steep, passFilter->pass);
            repaintNeeded = true;
        }
    }
    else if (auto* wah = std::get_if<WahSweep>(&model))
    {
        const auto position = wah->positionParameter->load(std::memory_order_relaxed);
        if (rateChanged || wah->position != position)
        {
            wah->position = position;
            wah->response = WahResponse::design(displayRate, position);
            repaintNeeded = true;
        }
    }
    else if (auto* resonant = std::get_if<Resonant>(&model))
    {
        const auto live = resonant->liveCutoff != nullptr ? resonant->liveCutoff->load(std::memory_order_relaxed) : 0.0f;
        const auto cutoff = enabled && live > 0.0f ? live : resonant->cutoffParameter->load(std::memory_order_relaxed);
        const auto resonance = resonant->resonanceParameter->load(std::memory_order_relaxed);
        const auto mode = resonantMode(resonant->modeParameter->load(std::memory_order_relaxed));
        const auto mix = resonant->mixParameter != nullptr ? resonant->mixParameter->load(std::memory_order_relaxed) : 100.0f;
        if (rateChanged || resonant->cutoff != cutoff || resonant->resonance != resonance
            || resonant->mode != mode || resonant->mix != mix)
        {
            resonant->cutoff = cutoff;
            resonant->resonance = resonance;
            resonant->mix = mix;
            resonant->mode = mode;
            resonant->response = ResonantResponse::design(displayRate, cutoff, resonance, mode, mix);
            repaintNeeded = true;
        }
    }
    else if (auto* acoustic = std::get_if<Acoustic>(&model))
    {
        const AcousticSimulator::Controls settings {
            acoustic->body->load(std::memory_order_relaxed), acoustic->air->load(std::memory_order_relaxed),
            acoustic->mix->load(std::memory_order_relaxed), acousticVoice(acoustic->voice->load(std::memory_order_relaxed))
        };
        if (rateChanged || acoustic->settings != settings)
        {
            acoustic->settings = settings;
            acoustic->response = AcousticSimulator::response(displayRate, settings);
            repaintNeeded = true;
        }
    }
    else if (auto* tone = std::get_if<ToneStack>(&model))
    {
        const ToneStackEqualizer::Controls settings { tone->bass->load(std::memory_order_relaxed),
                                                      tone->middle->load(std::memory_order_relaxed),
                                                      tone->treble->load(std::memory_order_relaxed) };
        if (rateChanged || tone->settings != settings)
        {
            tone->settings = settings;
            tone->response = ToneStackEqualizer::response(displayRate, settings);
            repaintNeeded = true;
        }
    }
    else
    {
        auto& graphic = std::get<Graphic>(model);
        for (auto& band : graphic.bands)
        {
            const auto gain = band.value->load(std::memory_order_relaxed);
            if (rateChanged || band.gain != gain)
            {
                band.gain = gain;
                band.response = PeakingStage::response(displayRate, band.definition.frequency, graphic.q, gain);
                repaintNeeded = true;
            }
        }
    }
    rate = displayRate;
    active = enabled;
    if (repaintNeeded)
        repaint();
}

bool EqResponse::available(Param parameter) const noexcept
{
    const auto* graphic = std::get_if<Graphic>(&model);
    if (graphic == nullptr)
        return true;
    const auto band = std::find_if(graphic->bands.begin(), graphic->bands.end(),
        [parameter](const Band& entry) { return entry.definition.parameter == parameter; });
    return band == graphic->bands.end() || PeakingStage::supports(rate, band->definition.frequency);
}

void EqResponse::paint(Graphics& graphics)
{
    const auto bounds = getLocalBounds();
    drawPanel(graphics, bounds);
    auto area = bounds.reduced(12, 9);
    auto heading = area.removeFromTop(20);
    drawText(graphics, "dB", heading.removeFromRight(24), 11.0f, muted, juce::Justification::centredRight);
    drawText(graphics, "Frequency response", heading, 13.0f, foreground);
    const auto* parametric = std::get_if<Parametric>(&model);
    const auto* passFilter = std::get_if<PassFilter>(&model);
    const auto* wah = std::get_if<WahSweep>(&model);
    const auto* resonant = std::get_if<Resonant>(&model);
    const auto* acoustic = std::get_if<Acoustic>(&model);
    const auto* tone = std::get_if<ToneStack>(&model);
    if (parametric != nullptr)
    {
        const auto gain = (parametric->gain > 0.0f ? "+" : "") + String(parametric->gain, 1);
        const auto readout = frequencyLabel(parametric->frequency, true) + "   " + gain + " dB   Q "
                             + String(parametric->q, 2).trimCharactersAtEnd("0").trimCharactersAtEnd(".");
        drawText(graphics, readout, area.removeFromBottom(16), 11.0f, active ? secondary : muted,
                 juce::Justification::centred);
    }
    else if (passFilter != nullptr)
    {
        const auto readout = frequencyLabel(passFilter->cutoff, true) + "   "
                             + String(ButterworthResponse::slopeDbPerOctave(passFilter->steep)) + " dB/oct";
        drawText(graphics, readout, area.removeFromBottom(16), 11.0f, active ? secondary : muted,
                 juce::Justification::centred);
    }
    else if (wah != nullptr)
    {
        const auto readout = frequencyLabel(wah->response.centreHz, true) + "   "
                             + String(juce::roundToInt(wah->position)) + "%";
        drawText(graphics, readout, area.removeFromBottom(16), 11.0f, active ? secondary : muted,
                 juce::Justification::centred);
    }
    else if (resonant != nullptr)
    {
        const auto readout = frequencyLabel(resonant->cutoff, true) + "   "
                             + resonantModeNames[index(resonant->mode)];
        drawText(graphics, readout, area.removeFromBottom(16), 11.0f, active ? secondary : muted,
                 juce::Justification::centred);
    }
    else if (acoustic != nullptr)
    {
        const auto readout = String(acousticVoiceNames[index(acoustic->settings.voice)]) + "   "
                             + String(juce::roundToInt(acoustic->settings.mix)) + "% wet";
        drawText(graphics, readout, area.removeFromBottom(16), 11.0f, active ? secondary : muted,
                 juce::Justification::centred);
    }
    auto plot = area.withTrimmedTop(7).withTrimmedLeft(28).withTrimmedRight(4).withTrimmedBottom(21).toFloat();
    if (plot.isEmpty())
        return;

    const auto highFrequency = std::min(axis.high, PeakingStage::upperFrequencyLimit(rate));
    const auto logSpan = std::log(highFrequency / axis.low);
    const auto xAt = [&](double frequency)
    {
        return plot.getX() + plot.getWidth() * static_cast<float>(std::log(frequency / axis.low) / logSpan);
    };
    const auto centreGain = 0.5f * static_cast<float>(axis.minimum + axis.maximum);
    const auto gainRange = 0.5f * static_cast<float>(axis.maximum - axis.minimum);
    const auto yAt = [&](float dB)
    {
        return plot.getCentreY() - 0.5f * plot.getHeight()
               * std::clamp((dB - centreGain) / gainRange, -1.0f, 1.0f);
    };

    graphics.setColour(recessed);
    graphics.fillRect(plot);
    for (int division = 4; division >= 0; --division)
    {
        const auto level = axis.minimum + (axis.maximum - axis.minimum) * division / 4;
        const auto y = yAt(static_cast<float>(level));
        graphics.setColour(level == 0 ? secondary.withAlpha(0.55f) : border);
        graphics.drawHorizontalLine(juce::roundToInt(y), plot.getX(), plot.getRight());
        const auto label = level > 0 ? "+" + String(level) : String(level);
        drawText(graphics, label, { area.getX(), juce::roundToInt(y) - 6, 21, 12 },
                 10.0f, secondary, juce::Justification::centredRight);
    }

    auto nextLabelStart = area.getX();
    const auto drawTick = [&](double frequency)
    {
        if (frequency < axis.low || frequency > highFrequency)
            return;
        const auto x = juce::roundToInt(xAt(frequency));
        const auto label = frequencyLabel(frequency, false);
        graphics.setColour(border);
        graphics.drawVerticalLine(x, plot.getY(), plot.getBottom());
        const auto labelWidth = 6 * label.length() + 5;
        const auto labelStart = x - labelWidth / 2;
        if (labelStart >= nextLabelStart)
        {
            drawText(graphics, label, { labelStart, juce::roundToInt(plot.getBottom()) + 4, labelWidth, 12 },
                     10.0f, secondary, juce::Justification::centred);
            nextLabelStart = labelStart + labelWidth + 2;
        }
    };
    if (parametric != nullptr || tone != nullptr)
    {
        for (const auto frequency : { 60.0, 100.0, 250.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
            drawTick(frequency);
    }
    else if (passFilter != nullptr || wah != nullptr || resonant != nullptr || acoustic != nullptr)
    {
        for (const auto frequency : { 10.0, 20.0, 50.0, 100.0, 250.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
            drawTick(frequency);
    }
    else
    {
        for (const auto& band : std::get<Graphic>(model).bands)
            drawTick(band.definition.frequency);
    }

    const auto colour = active ? accent : muted;
    juce::Path curve;
    const auto drawCurve = [&](auto magnitude, double centre)
    {
        constexpr int points = 161;
        auto previousFrequency = axis.low;
        for (int i = 0; i < points; ++i)
        {
            const auto unit = static_cast<float>(i) / static_cast<float>(points - 1);
            const auto frequency = axis.low * std::exp(logSpan * unit);
            if (previousFrequency < centre && centre < frequency)
                curve.lineTo(xAt(centre), yAt(static_cast<float>(magnitude(centre))));
            const auto x = plot.getX() + plot.getWidth() * unit;
            const auto y = yAt(static_cast<float>(magnitude(frequency)));
            if (i == 0)
                curve.startNewSubPath(x, y);
            else
                curve.lineTo(x, y);
            previousFrequency = frequency;
        }
    };
    const auto drawMarkedCurve = [&](auto evaluate, double frequency)
    {
        drawCurve(evaluate, frequency);
        if (frequency >= axis.low && frequency <= highFrequency)
        {
            const auto x = xAt(frequency);
            graphics.setColour(colour.withAlpha(0.28f));
            graphics.drawVerticalLine(juce::roundToInt(x), plot.getY(), plot.getBottom());
            const auto centre = juce::Point<float>(x, yAt(static_cast<float>(evaluate(frequency))));
            graphics.setColour(colour);
            graphics.fillEllipse(Rectangle<float>(5.0f, 5.0f).withCentre(centre));
        }
    };
    if (parametric != nullptr)
    {
        drawMarkedCurve([this, parametric](double frequency)
        {
            return parametric->coefficients.magnitudeDb(rate, frequency);
        }, parametric->frequency);
    }
    else if (passFilter != nullptr)
    {
        drawMarkedCurve([this, passFilter](double frequency)
        {
            return passFilter->response.magnitudeDb(prewarpFrequency(rate, frequency));
        }, passFilter->cutoff);
    }
    else if (wah != nullptr)
    {
        drawMarkedCurve([this, wah](double frequency)
        {
            return wah->response.magnitudeDb(rate, frequency);
        }, wah->response.centreHz);
    }
    else if (resonant != nullptr)
    {
        drawMarkedCurve([this, resonant](double frequency)
        {
            return resonant->response.magnitudeDb(rate, frequency);
        }, resonant->cutoff);
    }
    else if (acoustic != nullptr)
    {
        drawCurve([this, acoustic](double frequency) { return acoustic->response.magnitudeDb(rate, frequency); }, 0.0);
    }
    else if (tone != nullptr)
    {
        drawCurve([this, tone](double frequency) { return tone->response.magnitudeDb(rate, frequency); }, 0.0);
    }
    else
    {
        const auto& bands = std::get<Graphic>(model).bands;
        drawCurve([&](double frequency)
        {
            const auto warped = prewarpFrequency(rate, frequency);
            double gain = 0.0;
            for (const auto& band : bands)
                gain += band.response.magnitudeDb(warped);
            return gain;
        }, 0.0);
    }
    auto fill = curve;
    fill.lineTo(plot.getRight(), yAt(0.0f));
    fill.lineTo(plot.getX(), yAt(0.0f));
    fill.closeSubPath();
    graphics.setColour(accent.withAlpha(active ? 0.17f : 0.07f));
    graphics.fillPath(fill);
    graphics.setColour(colour);
    graphics.strokePath(curve, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
} // namespace cyfrin::ui
